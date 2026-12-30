"""Experiment: how much of the whole decompilation compiles as is?
1. generates handlers_gen.inc with EVERY function of data/decomp.c (a copy of the generator gets the selection injected; the repository's
   generator is not modified) and keeps that file aside, then restores the normal generated files;
2. compiles the functions in small chunks (the compiler stops at 100 errors per file), each chunk = the head of game_test.c (declarations, shims)
   + scenes_gen.inc + the prelude of the generated file (prototypes, defines) + 40 functions;
3. tallies the errors per function and per kind.   Usage: python -I tools/experiments/full_recompile.py [chunk_size]"""
import os, re, shutil, subprocess, sys, collections, concurrent.futures as cf
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace(chr(92), '/')
BUILD = ROOT + '/build'; GEN = ROOT + '/gen'; SRC = ROOT + '/src'
CH = int(sys.argv[1]) if len(sys.argv) > 1 and sys.argv[1].isdigit() else 40
WORK = BUILD + '/fullrc'; os.makedirs(WORK, exist_ok=True)
KEEP = ['handlers_gen.inc', 'savevars_gen.inc']
def gen_all():
    for k in KEEP: shutil.copy2(BUILD + '/' + k, BUILD + '/' + k + '.keep')
    try:
        src = open(GEN + '/gen_handlers.py', encoding='utf-8').read()
        a = 'funcs = [f for f in funcs if f not in excl]'; assert a in src
        inject = a + chr(10) + "for _f in FULLBODY: body.setdefault(_f, FULLBODY[_f])" + chr(10) + \
            "funcs = sorted(f for f in FULLBODY if f not in defined and f not in SPECIAL and re.search(r'^(?:static )?(?:void|int|undefined[0-9]?|uint|char|byte|bool|short|ushort|float|double|undefined4 \*|int \*) *(?:__fastcall |__thiscall |__stdcall )?' + f + chr(92) + '(', body[f], re.M))" + chr(10)
        tmp = GEN + '/_gen_all_tmp.py'; open(tmp, 'w', encoding='utf-8').write(src.replace(a, inject, 1))
        r = subprocess.run([sys.executable, '-I', tmp], capture_output=True, text=True, cwd=BUILD); print(r.stdout.strip().splitlines()[-1:], r.stderr[-200:])
        os.remove(tmp); shutil.copy2(BUILD + '/handlers_gen.inc', WORK + '/all_handlers.inc')
    finally:
        for k in KEEP: shutil.move(BUILD + '/' + k + '.keep', BUILD + '/' + k)
if '--inc' in sys.argv: shutil.copy2(sys.argv[sys.argv.index('--inc') + 1], WORK + '/all_handlers.inc')      # e.g. build/native_all.inc (gen/gen_native.py)
elif not os.path.exists(WORK + '/all_handlers.inc') or '--regen' in sys.argv: gen_all()
lines = open(WORK + '/all_handlers.inc', encoding='latin1').read().split(chr(10))
starts = []      # a definition starts at `int FUN_x(` whose parameter list (possibly on several lines) is not followed by ';'
for i, l in enumerate(lines):
    if not re.match(r'^int FUN_[0-9a-f]{8}\(', l): continue
    j = i; depth = 0; txt = ''
    while j < len(lines):
        txt += lines[j]; depth = txt.count('(') - txt.count(')')
        if depth <= 0: break
        j += 1
    if not txt.rstrip().endswith(';'): starts.append(i)
bodies = []   # (name, first line, last line)
for i in starts:
    d = 0; seen = False; j = i
    while j < len(lines):
        d += lines[j].count('{') - lines[j].count('}'); seen = seen or '{' in lines[j]
        if seen and d <= 0: break
        j += 1
    if j > i: bodies.append((re.match(r'^int (FUN_[0-9a-f]{8})', lines[i]).group(1), i, j))      # one-liners (stubs) stay in the prelude
first_big = next(b for b in bodies if b[2] > b[1])[1]      # the stubs (one-liners) and the prototypes come before the first real body
prelude = lines[:first_big]
print('bodies:', len(bodies), 'prelude lines:', len(prelude))
NATIVE = '--native' in sys.argv
head = ['#include "native_stdafx.h"'] if NATIVE else open(SRC + '/game_test.c', encoding='latin1').read().split(chr(10))[:486]
chunks = [bodies[i:i + CH] for i in range(0, len(bodies), CH)]
s2 = open(GEN + '/build_and_prune.py', encoding='utf-8').read().split('def load(p)')[0].replace("ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace(chr(92), '/')", "ROOT = %r" % ROOT)
ns = {'__file__': GEN + '/build_and_prune.py'}; os.chdir(BUILD); exec(s2, ns); BAT = ns['BAT']; SDL = ns['SDL']
def compile_chunk(ch, tag):
    path = '%s/c%s.c' % (WORK, tag); owners = []
    out = list(head) + ([] if NATIVE else ['#include "scenes_gen.inc"']) + prelude; first = len(out)
    for name, a, b in ch:
        for k in range(a, b + 1): owners.append(name)
        out += lines[a:b + 1]
    open(path, 'w', encoding='latin1').write(chr(10).join(out) + chr(10))
    W = lambda x: x.replace('/', chr(92)); cmd = ('cmd /c ""%s" >nul 2>&1 && cd /d "%s" && cl /nologo /w /TC /c /errorReport:none /I"%s" /I"%s" /I"%s" /I"%s\include" "%s" /Fo"%s.obj" > "%s.log" 2>&1"') % (BAT, W(BUILD), W(ROOT + '/native'), W(SRC), W(BUILD), SDL, W(path), W(path), W(path))
    subprocess.run(cmd, shell=True)
    log = open(path + '.log', encoding='cp850', errors='replace').read()
    if 'C1003' in log and len(ch) > 1:      # the compiler stopped at 100 errors: some functions were not looked at, split
        h = len(ch) // 2; return compile_chunk(ch[:h], tag + 'a') + compile_chunk(ch[h:], tag + 'b')
    res = []
    for m in re.finditer(r'c%s\.c\((\d+)\) *: (?:fatal )?error (C\d+): ([^\n]*)' % tag, log):
        ln = int(m.group(1)) - 1 - first
        fn = owners[ln] if 0 <= ln < len(owners) else None
        res.append((fn, m.group(2), re.sub(r"'[^']*'", "'X'", m.group(3))[:70]))
    return res
def run(ci): return ci, compile_chunk(chunks[ci], '%03d' % ci)
allres = []
with cf.ThreadPoolExecutor(6) as ex:
    for ci, res in ex.map(run, range(len(chunks))): allres += res
fns = collections.defaultdict(set); kinds = collections.Counter()
for fn, code, msg in allres:
    if fn: fns[fn].add(code); kinds[(code, msg)] += 1
    else: kinds[(code, 'outside the functions: ' + msg)] += 1
print('functions:', len(bodies), '| with at least one error:', len(fns), '| error lines:', len(allres))
for (code, msg), c in kinds.most_common(30): print('%5d  %s  %s' % (c, code, msg))
open(ROOT + '/docs/FULL_RECOMPILE.txt', 'w').write('functions %d, with errors %d, error lines %d\n' % (len(bodies), len(fns), len(allres)) + chr(10).join('%d %s %s' % (c, code, msg) for (code, msg), c in kinds.most_common(80)) + chr(10) + 'failing: ' + ' '.join(sorted(fns)))
