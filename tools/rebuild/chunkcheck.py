"""chunkcheck.py: which functions of build/native_all.inc do not compile?  (the compiler stops after 100 errors per file, so: chunks)
  python -I tools/rebuild/chunkcheck.py ENV_BAT [chunk_size]      -> build/chunkcheck/failing.txt (one function name per line) and error kinds"""
import os, re, subprocess, sys, collections, bisect, concurrent.futures as cf
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace(chr(92), '/')
BUILD = ROOT + '/build'; W = BUILD + '/chunkcheck'; os.makedirs(W, exist_ok=True)
bat = sys.argv[1]; CH = int(sys.argv[2]) if len(sys.argv) > 2 else 40
L = open(BUILD + '/native_all.inc', encoding='latin1').read().split('\n')
starts = [i for i, l in enumerate(L) if re.match(r'^(?:int|void) (?:__stdcall )?FUN_[0-9a-f]{8}(?:_recompiled)?\(', l) and not l.rstrip().endswith(';')]
name_at = {i: re.match(r'^(?:int|void) (?:__stdcall )?(FUN_[0-9a-f]{8}(?:_recompiled)?)', L[i]).group(1) for i in starts}
pre = L[:starts[0]]
chunks = [starts[i:i + CH] for i in range(0, len(starts), CH)]
def run(ci):
    ch = chunks[ci]; end = starts[starts.index(ch[-1]) + 1] if starts.index(ch[-1]) + 1 < len(starts) else len(L)
    text = pre + L[ch[0]:end]; off = len(pre) - ch[0]       # line in the chunk file = original line + off
    f = '%s/c%04d.c' % (W, ci)
    open(f, 'w', encoding='latin1').write('#include "native_stdafx.h"\n' + '\n'.join(text) + '\n')
    r = subprocess.run('cmd /c "call %s && cd /d %s && cl /nologo /w /TC /Zs /I ..\\..\\native /I .. /errorReport:none c%04d.c"' % (bat.replace('/', chr(92)), W.replace('/', chr(92)), ci), capture_output=True, text=True, shell=True)
    res = []
    for m in re.finditer(r'c%04d\.c\((\d+)\): (?:fatal )?error (C\d+): (.*)' % ci, r.stdout):
        ln = int(m.group(1)) - 1 - 1 - off      # minus the added include line, back to the original numbering
        if ln < ch[0]: res.append(('<prelude>', m.group(2), m.group(3)[:80])); continue
        k = starts[bisect.bisect_right(starts, ln) - 1]; res.append((name_at[k], m.group(2), m.group(3)[:80]))
    return res
bad = collections.defaultdict(list)
with cf.ThreadPoolExecutor(max_workers=6) as ex:
    for res in ex.map(run, range(len(chunks))):
        for n, c, t in res: bad[n].append((c, t))
open(W + '/failing.txt', 'w').write('\n'.join(sorted(n for n in bad if n != '<prelude>')) + '\n')
kinds = collections.Counter(c + ' ' + re.sub(r"'[^']*'", "'_'", t) for v in bad.values() for c, t in v)
print('functions:', len(starts), 'failing:', len([n for n in bad if n != '<prelude>']), 'prelude errors:', len(bad.get('<prelude>', [])))
for k, v in kinds.most_common(25): print(v, k)
