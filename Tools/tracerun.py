"""Run one build script with dependency tracing: every file the compiler, resource compiler and linker read is logged.

    python -I Tools/tracerun.py <tracefile> <script.py> [args...]

Patches subprocess.run in-process before running <script.py> (Tools/build.py, build_fxsdk.py, build_fxlibs.py,
recomp/tools/engine_link.py all call cl/link/lib through it): cl gets /showIncludes, link gets /VERBOSE:LIB, and the
sources, included headers and searched libraries are appended to <tracefile> (one absolute path per line). Used by
build_all.py --trace and Tools/vendor_deps.py to find which External/ThirdParty files the build really needs.
"""
import os, re, runpy, subprocess, sys, threading

trace_path, script = sys.argv[1], sys.argv[2]
sys.argv = sys.argv[2:]
_lock = threading.Lock()
_real_run = subprocess.run
_abs = re.compile(r'([A-Za-z]:\\[^\r\n"]*?)\s*:?\s*$')


def _record(paths):
    paths = [os.path.normpath(p) for p in paths if p and os.path.isfile(p)]
    if paths:
        with _lock, open(trace_path, 'a', encoding='utf-8') as fh:
            fh.write('\n'.join(paths) + '\n')


def _traced_run(cmd, *a, **k):
    if not isinstance(cmd, list) or not cmd:
        return _real_run(cmd, *a, **k)
    tool = os.path.basename(str(cmd[0])).lower()
    found = []
    if tool in ('cl', 'cl.exe'):
        cmd = cmd[:1] + ['/showIncludes'] + cmd[1:]
        cwd = k.get('cwd') or os.getcwd()
        for x in cmd[1:]:
            if not x.startswith(('/', '-', '@')):
                found.append(os.path.join(cwd, x))      # the source file
    elif tool in ('link', 'link.exe'):
        cmd = cmd[:1] + ['/VERBOSE:LIB'] + cmd[1:]
    elif tool in ('rc', 'rc.exe'):
        cwd = k.get('cwd') or os.getcwd()
        found += [os.path.join(cwd, x) for x in cmd[1:] if x.lower().endswith('.rc')]
    p = _real_run(cmd, *a, **k)
    if tool in ('cl', 'cl.exe', 'link', 'link.exe') and isinstance(p.stdout, str):
        keep = []
        for line in p.stdout.splitlines():
            s = line.strip()
            if tool.startswith('cl') and ':' in s and not re.search(r'\b(error|warning)\b', s, re.I):
                m = _abs.search(s)
                if m and s.find(m.group(1)) > 0 and os.path.isfile(m.group(1).strip()):
                    found.append(m.group(1).strip())   # "Note: including file:   C:\...\x.h" (any UI language)
                    continue
            if tool.startswith('link') and s.lower().startswith(('searching ', 'searched ')):
                q = s.split(' ', 1)[1].rstrip(':').strip()
                if q.lower().endswith('.lib'):
                    found.append(q)
                continue
            keep.append(line)
        p.stdout = '\n'.join(keep) + ('\n' if keep else '')
    _record(found)
    return p


subprocess.run = _traced_run
runpy.run_path(script, run_name='__main__')
