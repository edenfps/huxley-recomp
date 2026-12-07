"""Build Gears/Huxley UE3 modules as static libs with the installed MSVC (x86), driven by the original .vcproj files.

Usage (from a vcvarsall x86 environment, or let build.cmd set it up):
    python -I Tools/build.py Core Engine ...        build those modules (Release config)
    python -I Tools/build.py Core --only UnName.cpp compile a subset (substring match)
    python -I Tools/build.py Core -k                keep going after errors, summary at end

Reads each module's <Module>.vcproj for the file list, ExcludedFromBuild, the PCH header and include dirs (Release|Win32),
then compiles with the flags of BuildConfig/BuildRelease.vsprops (/Zp4 /MD /GR- /O2 ...) plus modern-compiler
relaxations, and archives Lib/Release/<Module>.lib. Objects go to Intermediate/<Module>/Release.
"""
import os, re, subprocess, sys, xml.etree.ElementTree as ET
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'Src')
CONFIG = 'Release|Win32'

# Module -> vcproj (relative to Src)
VCPROJ = {
    'Launch': 'Launch/PCLaunch-WarGame.vcproj',
}

BASE_DEFINES = ['NDEBUG', '_WINDOWS', 'UNICODE', '_UNICODE', 'WIN32', '_WIN32_WINNT=0x0501', 'WINVER=0x0500',
                '_CRT_SECURE_NO_DEPRECATE', '_CRT_SECURE_NO_WARNINGS', '_CRT_NON_CONFORMING_SWPRINTFS',
                '_ALLOW_KEYWORD_MACROS', '_USE_32BIT_TIME_T', 'WINDOWS_IGNORE_PACKING_MISMATCH']
BASE_FLAGS = ['/nologo', '/c', '/Zp4', '/MD', '/GR-', '/EHsc', '/O2', '/Oy-', '/arch:SSE2', '/W3', '/Zm1000',
              '/permissive', '/Zc:forScope', '/Zc:wchar_t', '/Zc:strictStrings-', '/Zc:twoPhase-', '/Zc:__cplusplus-',
              '/Zc:hiddenFriend-', '/Zc:referenceBinding-', '/Zc:rvalueCast-',
              '/std:c++14', '/bigobj', '/FS', '/Z7',
              '/wd4996', '/wd4819', '/wd4100', '/wd4244', '/wd4267', '/wd4311', '/wd4312', '/wd4302', '/wd4838', '/wd4005',
              '/wd4291', '/wd4068', '/wd4091', '/wd4595', '/wd4456', '/wd4457', '/wd4458', '/wd4459', '/wd4477',
              '/wd4840', '/wd5208', '/wd4805', '/wd4800', '/wd4018', '/wd4146', '/wd4244', '/wd4101', '/wd4189',
              '/wd4065', '/wd4310', '/wd4127', '/wd4505', '/wd4702', '/wd4706', '/wd4512', '/wd4245', '/wd4389']


FORCE = False


def cfg_attr(el, name):
    """Value of attribute `name` on the Release|Win32 FileConfiguration/Tool under file element `el`, or None."""
    for fc in el.findall('FileConfiguration'):
        if fc.get('Name') == CONFIG:
            if name in fc.attrib:
                return fc.get(name)
            for t in fc.findall('Tool'):
                if name in t.attrib:
                    return t.get(name)
    return None


def parse_vcproj(module):
    rel = VCPROJ.get(module, f'{module}/{module}.vcproj')
    path = os.path.join(SRC, rel)
    raw = open(path, 'rb').read()
    raw = re.sub(rb'encoding="[^"]*"', b'encoding="utf-8"', raw, count=1)
    try:
        raw.decode('utf-8')
    except UnicodeDecodeError:
        raw = raw.decode('mbcs', 'replace').encode('utf-8')
    root = ET.fromstring(raw)
    projdir = os.path.dirname(path)
    inc, defines, pch = [], [], None
    for c in root.iter('Configuration'):
        if c.get('Name') != CONFIG:
            continue
        for t in c.findall('Tool'):
            if t.get('Name') == 'VCCLCompilerTool':
                inc = [d.strip().strip('"') for d in (t.get('AdditionalIncludeDirectories') or '').replace(',', ';').split(';') if d.strip()]
                defines = [d for d in (t.get('PreprocessorDefinitions') or '').split(';') if d]
                if t.get('UsePrecompiledHeader') in ('2', '3'):
                    pch = t.get('PrecompiledHeaderThrough')
    files = []
    for f in root.iter('File'):
        rp = f.get('RelativePath')
        if not rp or not rp.lower().endswith(('.cpp', '.c')):
            continue
        if (cfg_attr(f, 'ExcludedFromBuild') or '').lower() == 'true':
            continue
        use = cfg_attr(f, 'UsePrecompiledHeader')
        if cfg_attr(f, 'PrecompiledHeaderThrough') and use != '1':
            use = '0'   # its own PCH path spelling: just compile it without the PCH
        files.append((os.path.normpath(os.path.join(projdir, rp)), use))
    inc = [os.path.normpath(os.path.join(projdir, d)) for d in inc if '$(' not in d]
    # Port additions not listed in the 2007 .vcproj: <Module>/Src/Port3240*.cpp (they include the module PCH first).
    srcdir = os.path.join(projdir, 'Src')
    if os.path.isdir(srcdir):
        known = {f.lower() for f, _ in files}
        for fn in sorted(os.listdir(srcdir)):
            p = os.path.normpath(os.path.join(srcdir, fn))
            if fn.startswith('Port3240') and fn.endswith('.cpp') and p.lower() not in known:
                files.append((p, None))
    return projdir, inc, defines, pch, files


def run(cmd, cwd):
    p = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True, errors='replace')
    return p.returncode, p.stdout + p.stderr


def build(module, only=None, keep=False, jobs=None, extra=()):
    projdir, inc, defines, pch, files = parse_vcproj(module)
    obj = os.path.join(ROOT, 'Intermediate', module, 'Release' + (('-' + os.environ['BUILD_TAG']) if os.environ.get('BUILD_TAG') else ''))
    os.makedirs(obj, exist_ok=True)
    libdir = os.path.join(ROOT, 'Lib', 'Release' + (('-' + os.environ['BUILD_TAG']) if os.environ.get('BUILD_TAG') else ''))
    os.makedirs(libdir, exist_ok=True)
    common = BASE_FLAGS + [f'/D{d}' for d in BASE_DEFINES + defines if d != 'NDEBUG'] + ['/DNDEBUG']
    common += [f'/I{d}' for d in inc + [os.path.join(ROOT, 'External', 'Bink', 'Include')]]
    common += list(extra)
    pchfile = os.path.join(obj, f'{module}.pch')
    # The vcproj marks one file UsePrecompiledHeader=1 (create); others use it unless =0.
    creator = next((f for f, u in files if u == '1'), None)
    sel = files if not only else [x for x in files if any(o.lower() in x[0].lower() for o in only)]
    errors = {}

    def objname(src):
        return os.path.join(obj, os.path.splitext(os.path.basename(src))[0] + '.obj')

    def compile_one(item):
        src, use = item
        flags = list(common)
        if pch and creator and use != '0' and src.lower().endswith('.cpp'):
            flags += [f'/Yu{pch}', f'/Fp{pchfile}']
        cmd = ['cl'] + flags + [f'/Fo{objname(src)}', src]
        rc, out = run(cmd, projdir)
        return src, rc, out

    # Incremental: an object is fresh when newer than its source and every header in the include dirs.
    def newest_header():
        m = 0
        for d in inc + [projdir, os.path.join(projdir, 'Src')]:   # module-private headers live in <Module>/Src
            if os.path.isdir(d) and 'External' not in d:
                for fn in os.listdir(d):
                    if fn.lower().endswith(('.h', '.inl')):
                        m = max(m, os.path.getmtime(os.path.join(d, fn)))
        return m
    hdr = newest_header()

    def fresh(src):
        o = objname(src)
        return (not FORCE and os.path.exists(o) and os.path.getmtime(o) > max(hdr, os.path.getmtime(src)))

    if pch and creator and not (fresh(creator) and os.path.exists(pchfile)):
        rc, out = run(['cl'] + common + [f'/Yc{pch}', f'/Fp{pchfile}', f'/Fo{objname(creator)}', creator], projdir)
        if rc:
            print(out)
            print(f'{module}: PCH creation failed ({os.path.basename(creator)})')
            return False
    todo = [x for x in sel if (x[0] != creator or not pch) and not fresh(x[0])]
    with ThreadPoolExecutor(jobs or os.cpu_count()) as ex:
        for src, rc, out in ex.map(compile_one, todo):
            if rc:
                errors[src] = out
                lines = [l for l in out.splitlines() if ' error ' in l or 'fatal error' in l]
                print(f'FAIL {os.path.relpath(src, SRC)} ({len(lines)} errors)')
                for l in lines[:6]:
                    print('   ', l.strip()[:300])
    logdir = os.path.join(ROOT, 'Intermediate', 'logs')
    os.makedirs(logdir, exist_ok=True)
    with open(os.path.join(logdir, module + (('-' + os.environ['BUILD_TAG']) if os.environ.get('BUILD_TAG') else '') + '.log'), 'w', encoding='utf-8') as fh:
        for src, out in errors.items():
            fh.write(f'==== {src}\n{out}\n')
    print(f'{module}: {len(todo) - len(errors)} compiled ({len(sel)} in module), {len(errors)} failed')
    if errors:
        return False
    objs = [objname(s) for s, _ in files]
    if only and not all(os.path.exists(o) for o in objs):
        print(f'{module}: --only build, some module objects missing - lib NOT updated')
        return True
    # --only used to skip the archive step, so the lib (and the linked exe) silently kept the old code; archive always.
    # Several builds (parallel agents) may archive the same module: serialise the archive step with a per-module lock file.
    import msvcrt, time
    lockpath = os.path.join(obj, 'lib.lock')
    lockfh = open(lockpath, 'a+')
    while True:
        try:
            msvcrt.locking(lockfh.fileno(), msvcrt.LK_NBLCK, 1)
            break
        except OSError:
            time.sleep(0.5)
    try:
        rsp = os.path.join(obj, 'lib.rsp')
        with open(rsp, 'w') as fh:
            fh.write('\n'.join(f'"{o}"' for o in objs))
        rc, out = run(['lib', '/nologo', f'/OUT:{os.path.join(libdir, module + ".lib")}', f'@{rsp}'], projdir)
    finally:
        lockfh.seek(0)
        msvcrt.locking(lockfh.fileno(), msvcrt.LK_UNLCK, 1)
        lockfh.close()
    if rc:
        print(out)
        return False
    print(f'{module}: {os.path.relpath(os.path.join(libdir, module + ".lib"), ROOT)}')
    return True


if __name__ == '__main__':
    args = sys.argv[1:]
    only, keep, extra = None, False, []
    if '--only' in args:
        i = args.index('--only'); only = args[i + 1].split(','); del args[i:i + 2]
    if '--force' in args:
        FORCE = True; args.remove('--force')
    if '-k' in args:
        keep = True; args.remove('-k')
    while any(a.startswith('-D') for a in args):
        a = next(a for a in args if a.startswith('-D')); args.remove(a); extra.append('/D' + a[2:])
    ok = True
    for m in args:
        ok = build(m, only, keep, extra=extra) and ok
        if not ok and not keep:
            break
    sys.exit(0 if ok else 1)
