"""Write build/names/<TAG>.tsv (code TAB verb0..verb4) for every scene from the emulated object-name tables (data/object_names_raw.json:
the per-scene name function the loader calls, run under Unicorn by tools/emu.py). Usage: python -I gen/gen_names.py"""
import os as _os
ROOT = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))).replace(chr(92), '/'); BUILD = ROOT + '/build'; DATA = ROOT + '/data'
import json, re
_os.chdir(BUILD); _os.makedirs('names', exist_ok=True)
names = json.load(open('fnames.json')); idx = {n: i for i, n in enumerate(names)}
raw = json.load(open(DATA + '/object_names_raw.json'))
byfn = {'FUN_' + k: v for k, v in raw.items()}
n = 0; miss = []
for tag, loader in re.findall(r'\{"([A-Z]\d\d)",(FUN_[0-9a-f]{8}),', open('scenes_gen.inc', encoding='latin1').read()):
    t = open('fn/f%04d.c' % idx[loader], encoding='latin1').read()
    fns = [f for f in re.findall(r'\bFUN_[0-9a-f]{8}\b', t) if f in byfn and byfn[f].get('status') == 'ok']
    if not fns: miss.append(tag); continue
    objs = byfn[fns[0]]['objects']
    lines = []
    for code in sorted(objs, key=int):
        lines.append(code + chr(9) + chr(9).join(objs[code]) + chr(13))
    open('names/%s.tsv' % tag, 'w', encoding='cp1252', errors='replace', newline=chr(10)).write(chr(10).join(lines) + chr(10))
    n += 1
print('names written for', n, 'scenes; no name function:', miss)
