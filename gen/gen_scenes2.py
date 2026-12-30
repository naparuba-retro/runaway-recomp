import os as _os; ROOT = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))).replace(chr(92), '/'); BUILD = ROOT + '/build'; DATA = ROOT + '/data'; GEN = ROOT + '/gen'; SRC = ROOT + '/src'; GAME = 'C:/Games/Runaway - A Road Adventure'
"""Generate scenes_gen.inc with loaders + scene state functions + state tables.
Run: python -I gen_scenes2.py   (needs fn/*.c, globals.h, spike.pch from the earlier harness)"""
import json, re, os, subprocess
os.chdir(BUILD)
CL = r'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Tools\MSVC\14.44.35207\bin\Hostx86\x86\cl.exe'
names = json.load(open('fnames.json')); res = json.load(open('results.json'))
idx = {n: i for i, n in enumerate(names)}
src = {n: open('fn/f%04d.c' % i, encoding='latin1').read() for n, i in idx.items()}
namefn = set(json.load(open(DATA + '/object_names_raw.json')).keys())
gl = open('globals.h', encoding='latin1').read()
elem = {}
for m in re.finditer(r'#define (DAT_[0-9a-f]{8}) \(\*\((.+?)(?:\(\*\)\[65536\]|\*)\)', gl):
    elem[m.group(1)] = m.group(2)

def patch(t):
    def r(m):
        n = m.group(1); return '((%s*)&%s)[' % (elem.get(n, 'undefined4'), n)
    t = re.sub(r'\(&(DAT_[0-9a-f]{8})\)\[', r, t)
    t = re.sub(r'&LAB_([0-9a-f]{8})', r'((void*)0x\1)', t)
    t = re.sub(r'goto (LAB_[0-9a-f]{8})', r'goto L_\1', t)              # goto targets must not collide with the LAB_ address macros
    t = re.sub(r'(?m)^(\s*)(LAB_[0-9a-f]{8}):\s*$', r'\1L_\2:;', t)     # and a C label needs a statement
    return t

EXTRA = {'FUN_005052b0', 'FUN_00471910', 'FUN_00472eb0', 'FUN_004aed00', 'FUN_004dbb20', 'FUN_0054c2a0', 'FUN_00565c90', 'FUN_00536a10'}
cands = [n for n, t in src.items() if 'FUN_00434e30();' in t and re.search(r's_RESOURCE_[A-Za-z]\d\d_', t)
         and (not res['f%04d.c' % idx[n]] or n in EXTRA)]
src = {n: (patch(t) if (n in EXTRA) else t) for n, t in src.items()}
bytag = {}
for n in cands:
    t = src[n]; tag = re.search(r's_RESOURCE_([A-Za-z]\d\d)_', t).group(1)
    primary = '&DAT_008e5e80,1,DAT_009514c4' in t
    hasname = any(('FUN_' + a) in t for a in namefn)
    bytag.setdefault(tag, []).append((not primary, not hasname, n))
chosen = {tag: sorted(v)[0][2] for tag, v in bytag.items()}
# scenes whose loader does not fit the usual shape (no hotspot block of their own): used by room functions (E04: a talking gag, ...)
for _t, _f in {'B01': 'FUN_0044ee50', 'E04': 'FUN_0048af30', 'E14': 'FUN_004ab5b0', 'F03': 'FUN_004bc500', 'I01': 'FUN_00447d80'}.items():
    if _t not in chosen and _f in src:
        src[_f] = patch(src[_f]); chosen[_t] = _f

# state functions: the callee invoked with 0xff by the loader
state = {}
for tag, ln in chosen.items():
    m = re.findall(r'\b(FUN_[0-9a-f]{8})\(0xff\);', src[ln])
    if m and m[0] in src: state[tag] = m[0]

# state functions that fail the whole-program build are listed in state_exclude.txt by build_and_prune.py
excl = set(open('state_exclude.txt').read().split()) if os.path.exists('state_exclude.txt') else set()
good = {}
for tag, sf in state.items():
    if sf in excl: continue
    src[sf] = patch(src[sf]); good[tag] = sf
print('state functions found', len(state), 'used', len(good), 'excluded', len(excl))

SHARED = {'FUN_00432f40', 'FUN_00432fe0', 'FUN_004332f0', 'FUN_004333c0', 'FUN_004334b0'}
# scene init functions (the call right after FUN_00436850 in the loader): perspective/scale, cursor types, item tables.
# They are compiled by gen_handlers.py (which has the full patch set); here they are only kept out of the stub list.
inits = set()
for tag, ln in chosen.items():
    m = re.search(r'FUN_00436850\(\);\s*(FUN_[0-9a-f]{8})\(\);', src[ln])
    if m and m.group(1) in src: inits.add(m.group(1))
inits.add('FUN_00436850')
json.dump(sorted(inits), open('inits.json', 'w'))
real = set(chosen.values()) | {'FUN_00434e30'} | set(good.values()) | SHARED
shims = {'FUN_00404e90', 'FUN_00439da0', 'FUN_0043b060', 'FUN_0043b440', 'FUN_0043b360', 'FUN_00401d70', 'FUN_00401ed0', 'FUN_0044ec90', 'FUN_00416e00', 'FUN_00590160', 'FUN_00436300', 'FUN_00454ef0', 'FUN_00468a40', 'FUN_00472650', 'FUN_0048b7c0', 'FUN_00434c20', 'FUN_004505f0', 'FUN_00402610', 'FUN_00402660', 'FUN_00433290', 'FUN_0040bf60', 'FUN_00590700', 'FUN_005903c0', 'FUN_0058fef0', 'FUN_004139b0', 'FUN_004107e0', 'FUN_00409070', 'FUN_00408e70', 'FUN_004073f0', 'FUN_00435200', 'FUN_00436170'}
calls = set()
for n in real: calls |= set(re.findall(r'\bFUN_[0-9a-f]{8}\b', src[n]))
stubs = sorted(calls - real - shims - inits)

def conv(t):
    body = t.split('\n', 1)[1]
    return re.sub(r'^void (FUN_[0-9a-f]{8})\(', r'int \1(', body, count=1, flags=re.M)

# flag tables: for each slot block of the state function find the flag variable and the constants it is compared with
def lit(s):
    if s.startswith("'"):
        b = s[1:-1]
        if b.startswith('\\x'): return int(b[2:], 16)
        return {'\\0': 0, '\\b': 8, '\\t': 9, '\\n': 10, '\\r': 13}.get(b, ord(b) if len(b) == 1 else 0)
    return int(s, 0)
states = []
for tag, sf in good.items():
    t = src[sf]
    hm = list(re.finditer(r"\(param_1 == ('[^']*'|\d+)\) \|\| \(param_1 == -1\)\)", t))
    for k, h in enumerate(hm):
        end = hm[k + 1].start() if k + 1 < len(hm) else len(t)
        b = t[h.end():end]; slot = lit(h.group(1))
        m = re.findall(r"\b(DAT_[0-9a-f]{8}) (?:==|!=) ('(?:\\x[0-9a-f]{2}|\\[0nrtb]|[^'\\])'|-?\d+)", t[h.start():h.end() + 200] + b)
        if not m: continue
        addr = m[0][0]
        consts = {lit(v) for a, v in m if a == addr}
        vals = sorted({0} | consts | ({1} if consts <= {0} else set()))
        vals = [v for v in vals if 0 <= v < 32]
        if len(vals) > 1: states.append((tag, slot, addr, vals))

out = ['/* generated by gen_scenes2.py */']
out += ['int %s(){return 0;}' % s for s in stubs]
# prototypes of every real function, so a function can be used as a value before its definition
for n in sorted(real):
    m = re.search(r'^(?:void|int) (FUN_[0-9a-f]{8})\(([^)]*)\)', src[n].split('\n', 1)[1], re.M)
    if m:
        params = 'char param_1' if (n in set(good.values()) and m.group(2) == 'void') else m.group(2)
        out.append('int %s(%s);' % (m.group(1), params))
emitted = set()
def emit(n, is_state=False):
    if n in emitted: return
    emitted.add(n); t = conv(src[n])
    if is_state: t = re.sub(r'^(int FUN_[0-9a-f]{8})\(void\)', r'\1(char param_1)', t, count=1, flags=re.M)
    out.append(t)
for n in sorted(SHARED | {'FUN_00434e30'}): emit(n)
for tag in sorted(chosen):
    emit(chosen[tag])
    if tag in good: emit(good[tag], True)
out.append('static const struct { const char* tag; int (*fn)(void); int (*state)(char); } g_scenes[]={')
for tag in sorted(chosen):
    out.append('  {"%s",%s,%s},' % (tag, chosen[tag], good.get(tag, '0')))
out.append('};')
out.append('static const struct { const char* tag; int slot; unsigned addr; int nvals; int vals[8]; } g_states[]={')
for tag, slot, addr, vals in sorted(states):
    out.append('  {"%s",%d,0x%s,%d,{%s}},' % (tag, slot, addr[4:], min(len(vals), 8), ','.join(str(v) for v in vals[:8])))
out.append('  {0,0,0,0,{0}}')
out.append('};')
open('scenes_gen.inc', 'w', encoding='latin1').write('\n'.join(out) + '\n')
print(len(chosen), 'scenes,', len(stubs), 'stubs,', len(states), 'state slots in', len({s[0] for s in states}), 'scenes')
