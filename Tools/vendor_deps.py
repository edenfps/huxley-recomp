"""Keep External/ and ThirdParty/ down to what the build really reads.

    python -I Tools/vendor_deps.py --trace FILE [--trace FILE2] [--src TREE] [--prune] [--dry-run]

FILE is a trace from `build.cmd --trace FILE` (or from Tools/tracerun.py around a build in another engine tree).
The needed set = every traced file under <TREE>/External or <TREE>/ThirdParty, plus the FaceFX .vcproj files the
FaceFX build scripts parse and the runtime DLLs build_all.py copies, minus the libraries the build itself writes.

  --src TREE  copy needed files that this repo lacks from TREE (an engine tree whose build produced the trace,
              e.g. after an engine change started including a new third-party header). Default: this repo.
  --prune     delete every file under this repo's External/ and ThirdParty/ that is not in the needed set.
"""
import glob, os, re, shutil, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOPS = ('External', 'ThirdParty')
ALWAYS = ['External/FaceFX/FxSDK/FxSDK.vcproj', 'External/FaceFX/FxCG/FxCG.vcproj',
          'External/FaceFX/FxAnalysis/FxAnalysis.vcproj', 'External/FaceFX/Studio/FxStudio.vcproj']
RUNTIME = ['ThirdParty/wxWidgets/lib/vc_dll/*.dll', 'External/nvtt/bin/nvtt.dll', 'External/nvtt/bin/cudart.dll',
           'External/FaceFX/Studio/External/libresample-0.1.3/libresample.dll']
# written by Tools/build_fxsdk.py / build_fxlibs.py on every build (git-ignored)
OUTPUTS = {'external/facefx/fxsdk/lib/win32/vs8/fxsdk_unreal_release.lib',
           'external/facefx/fxcg/lib/win32/vs8/fxcg_unreal_release.lib',
           'external/facefx/fxanalysis/lib/win32/vs8/fxanalysis171_unreal_release.lib',
           'thirdparty/lib/fxstudio.lib'}
# the libraries' license files are kept even though the build never reads them
LICENSE = re.compile(r'(?i)^(copying.*|licen[cs]e.*|copyright.*|readme.*|.*_license\.txt|.*_readme\.txt|lgpl\.txt|gpl\.txt|licendoc\.txt|preamble\.txt)$')


def needed(traces, src):
    src = os.path.normcase(os.path.realpath(src))
    out = set()
    for t in traces:
        for line in open(t, encoding='utf-8', errors='replace'):
            p = os.path.normcase(os.path.normpath(line.strip()))
            if not p:
                continue
            for base in {src, os.path.normcase(os.path.abspath(src))}:
                if p.startswith(base + os.sep):
                    rel = p[len(base) + 1:].replace('\\', '/')
                    if rel.split('/')[0] in ('external', 'thirdparty'):
                        out.add(rel)
    out |= {p.lower() for p in ALWAYS}
    for pat in RUNTIME:
        for h in glob.glob(os.path.join(src, pat)):
            out.add(os.path.relpath(h, src).replace('\\', '/').lower())
    return out - OUTPUTS


def main():
    a = sys.argv[1:]
    traces = [a[i + 1] for i, x in enumerate(a) if x == '--trace']
    if not traces:
        sys.exit(__doc__)
    src = a[a.index('--src') + 1] if '--src' in a else ROOT
    dry = '--dry-run' in a
    need = needed(traces, src)
    # case-insensitive lookup of the real spelling in the source tree
    real = {}
    for top in TOPS:
        for d, _, fs in os.walk(os.path.join(src, top)):
            for f in fs:
                rel = os.path.relpath(os.path.join(d, f), src).replace('\\', '/')
                real[rel.lower()] = rel
    missing_src = sorted(n for n in need if n not in real)
    copied = 0
    for n in sorted(need):
        if n not in real:
            continue
        dst = os.path.join(ROOT, real[n])
        if not os.path.exists(dst):
            copied += 1
            print('add', real[n])
            if not dry:
                os.makedirs(os.path.dirname(dst), exist_ok=True)
                shutil.copy2(os.path.join(src, real[n]), dst)
    pruned = 0
    if '--prune' in a:
        for top in TOPS:
            for d, _, fs in os.walk(os.path.join(ROOT, top), topdown=False):
                for f in fs:
                    p = os.path.join(d, f)
                    rel = os.path.relpath(p, ROOT).replace('\\', '/').lower()
                    if rel not in need and rel not in OUTPUTS and not LICENSE.search(f):
                        pruned += 1
                        if not dry:
                            os.remove(p)
                if not dry and not os.listdir(d):
                    os.rmdir(d)
    for n in missing_src:
        print('WARNING: traced but not found in source tree:', n)
    print(f'needed {len(need)} files; added {copied}; pruned {pruned}{" (dry run)" if dry else ""}')


if __name__ == '__main__':
    main()
