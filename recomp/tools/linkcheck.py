"""Summarise a /FORCE link of all recomp objects: unresolved symbols (by kind) and duplicate definitions.

    python -I linkcheck.py <linkcheck.txt>     -> prints a summary, writes <dir>/linkcheck-unresolved.tsv"""
import sys, re, os, collections
txt = open(sys.argv[1], encoding='mbcs', errors='replace').read()
unres = collections.Counter()
for m in re.finditer(r'LNK2001: unresolved external symbol "?([^"\r\n]+?)"? \(([^)]+)\)|LNK2019: unresolved external symbol "?([^"\r\n]+?)"? \(([^)]+)\) referenced', txt):
    pretty = m.group(1) or m.group(3)
    unres[pretty.strip()] += 1
dups = sorted(set(re.findall(r'LNK(?:2005|4006): "?([^"\r\n]+?)"? \(([^)]+)\) already defined', txt)))
fatal = re.findall(r'fatal error LNK\d+: [^\r\n]+', txt)
def kind(s):
    if re.search(r'\bU(Object|Class|Struct|Function|Property|Engine|GameEngine|World|Level|Actor)\b|\bA(Actor|Pawn|Controller|PlayerController|Vehicle|Weapon|Info|GameInfo)\b|\bF(Name|String|Output|Archive|Frame|Vector|Rotator|Matrix|Quat|Canvas|URL|Socket)\b|\bG(Log|Engine|World|Natives|Error|Malloc|Config|Sys)\b|\bapp[A-Z]', s):
        return 'engine'
    if re.search(r'Huxley|Hux|^Hx|CClientTcpLink|FHuxleyTcpLink|CMMOPermission|P2P|ItemStore|g_lp|IGS', s):
        return 'huxley'
    return 'other'
by = collections.defaultdict(list)
for s, n in unres.items(): by[kind(s)].append((n, s))
out = os.path.join(os.path.dirname(sys.argv[1]), 'linkcheck-unresolved.tsv')
with open(out, 'w', encoding='utf-8') as f:
    f.write('kind\trefs\tsymbol\n')
    for k in ('huxley', 'engine', 'other'):
        for n, s in sorted(by[k], key=lambda x: -x[0]): f.write('%s\t%d\t%s\n' % (k, n, s))
print('unresolved symbols:', len(unres), {k: len(v) for k, v in by.items()})
for f in fatal: print('FATAL', f)
print('duplicate definitions:', len(dups))
for d in dups[:40]: print('  DUP', d[0])
print('top unresolved huxley:')
for n, s in sorted(by['huxley'], key=lambda x: -x[0])[:40]: print('  %3d %s' % (n, s))
print('full list:', out)
