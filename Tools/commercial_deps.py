r"""The commercial SDK files the build needs but this repository does not contain (list: Tools/commercial_deps.txt).

    fetch_deps.cmd <Development\External> [--src <Development\Src>]      copy them in from a UE3 Development tree
    python -I Tools/commercial_deps.py check                              report missing or changed files (build_all.py)

fetch checks every listed file in the source tree (size + SHA-256) before it copies anything, so a wrong or incomplete
tree changes nothing here. Files with a patch= entry are the unmodified vendor files; this port's changes to them
(Tools/commercial_patches) are applied after copying. The copied files are git-ignored.
"""
import hashlib, json, os, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MANIFEST = os.path.join(ROOT, 'Tools', 'commercial_deps.txt')

LAYOUT = r"""Expected source layout (a UE3 Development tree of the Gears of War 2007 era):

  <Development>\External\FaceFX\FxSDK\         FaceFX SDK sources            (OC3 Entertainment)
  <Development>\External\FaceFX\FxCG\          FaceFX coarticulation sources (OC3 Entertainment)
  <Development>\External\FaceFX\FxAnalysis\    FaceFX analysis sources + prebuilt Fonix analysis library
  <Development>\External\FaceFX\Studio\        FaceFX Studio sources         (OC3 Entertainment)
  <Development>\External\lzopro\               LZO Professional headers + lzopro.lib (Oberhumer)
  <Development>\Src\Engine\FaceFX\             FaceFX UE3 graph nodes        (OC3 Entertainment)
  <Development>\Src\UnrealEd\FaceFX\           FaceFX UE3 editor glue        (OC3 Entertainment)
  <Development>\Src\Engine\Bink\Src\           BinkTextures*                 (RAD Game Tools)

Pass the External folder; Src is taken from the folder next to it unless --src names it.
The exact file list with sizes and SHA-256 hashes is Tools\commercial_deps.txt."""


def load():
    out = []
    for line in open(MANIFEST, encoding='utf-8'):
        line = line.rstrip('\r\n')
        if not line or line.startswith('#'):
            continue
        cols = line.split('\t')
        e = {'vendor': cols[0], 'size': int(cols[1]), 'sha': cols[2], 'path': cols[3], 'patch': None}
        for c in cols[4:]:
            if c.startswith('patch='):
                e['patch'] = json.load(open(os.path.join(ROOT, c[6:]), encoding='utf-8'))
        out.append(e)
    return out


def digest(data):
    return hashlib.sha256(data).hexdigest()


def final(e):
    """(size, sha256) of the file as the build uses it."""
    return (e['patch']['result_size'], e['patch']['result_sha256']) if e['patch'] else (e['size'], e['sha'])


def apply_patch(data, p):
    lines = data.splitlines(keepends=True)
    out, pos = [], 0
    for i1, i2, new in p['ops']:
        out += lines[pos:i1]
        out += [l.encode('latin-1') for l in new]
        pos = i2
    return b''.join(out + lines[pos:])


def check():
    """Problems with the commercial files in this repository: list of (path, 'missing' | 'differs')."""
    bad = []
    for e in load():
        p = os.path.join(ROOT, e['path'])
        size, sha = final(e)
        if not os.path.isfile(p):
            bad.append((e['path'], 'missing'))
        elif os.path.getsize(p) != size or digest(open(p, 'rb').read()) != sha:
            bad.append((e['path'], 'differs'))
    return bad


def report(bad, limit=40):
    for path, why in bad[:limit]:
        print(f'  {why:8} {path}', file=sys.stderr)
    if len(bad) > limit:
        print(f'  ... and {len(bad) - limit} more', file=sys.stderr)


def fetch(argv):
    pos = [a for a in argv if not a.startswith('--')]
    src = argv[argv.index('--src') + 1] if '--src' in argv else None
    if src in pos:
        pos.remove(src)
    if len(pos) != 1:
        print('usage: fetch_deps.cmd <path-to-Development\\External> [--src <path-to-Development\\Src>]\n')
        print(LAYOUT)
        return 2
    ext = os.path.abspath(pos[0])
    if not os.path.isdir(os.path.join(ext, 'FaceFX')) and os.path.isdir(os.path.join(ext, 'External', 'FaceFX')):
        ext = os.path.join(ext, 'External')                       # the Development folder itself was given
    src = os.path.abspath(src) if src else os.path.join(os.path.dirname(ext), 'Src')
    if not os.path.isdir(ext):
        print(f'fetch_deps: folder not found: {ext}\n\n{LAYOUT}', file=sys.stderr)
        return 1
    bases = {'External': ext, 'Src': src}
    entries = load()
    bad, todo = [], []
    for e in entries:
        top, rest = e['path'].split('/', 1)
        sp = os.path.join(bases[top], *rest.split('/'))
        if not os.path.isfile(sp):
            bad.append((sp, 'missing'))
            continue
        data = open(sp, 'rb').read()
        if len(data) == e['size'] and digest(data) == e['sha']:
            if e['patch']:
                data = apply_patch(data, e['patch'])
                if digest(data) != e['patch']['result_sha256']:
                    bad.append((sp, 'patch failed'))
                    continue
        elif not (e['patch'] and (len(data), digest(data)) == final(e)):    # already carries this port's changes
            bad.append((sp, 'differs'))
            continue
        todo.append((e, data))
    if bad:
        print(f'fetch_deps: {len(bad)} of {len(entries)} required files are missing or differ from '
              f'Tools\\commercial_deps.txt - nothing was copied:', file=sys.stderr)
        report(bad)
        print(f'\n{LAYOUT}', file=sys.stderr)
        return 1
    counts = {}
    for e, data in todo:
        dst = os.path.join(ROOT, e['path'])
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        if not (os.path.isfile(dst) and open(dst, 'rb').read() == data):
            with open(dst, 'wb') as fh:
                fh.write(data)
        counts[e['vendor']] = counts.get(e['vendor'], 0) + 1
    print(f'fetch_deps: {len(todo)} files in place and verified (' +
          ', '.join(f'{v} {n}' for v, n in sorted(counts.items())) + '). Now run build.cmd.')
    return 0


def main():
    a = sys.argv[1:]
    if a[:1] == ['fetch']:
        return fetch(a[1:])
    if a[:1] == ['check']:
        bad = check()
        if bad:
            print(f'{len(bad)} commercial SDK files missing or changed:', file=sys.stderr)
            report(bad)
            return 1
        print('commercial SDK files: all present')
        return 0
    print(__doc__)
    return 2


if __name__ == '__main__':
    sys.exit(main())
