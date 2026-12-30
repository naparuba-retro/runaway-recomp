"""Map the compile errors of build/native_build.log to the generated functions of build/native_all.inc: python -I tools/experiments/errmap.py"""
import os as _os; _REPO = _os.path.dirname(_os.path.dirname(_os.path.dirname(_os.path.abspath(__file__)))).replace(chr(92), '/')
import re, bisect
ROOT = (_REPO)
log = open(ROOT + '/build/native_build.log', encoding='cp850', errors='replace').read()
L = open(ROOT + '/build/native_all.inc', encoding='latin1').read().split(chr(10))
starts = [(i, re.match(r'int (FUN_\w+)', l).group(1)) for i, l in enumerate(L) if re.match(r'int FUN_[0-9a-f]{8}\(', l)]
idx = [s[0] for s in starts]; errs = {}
for m in re.finditer(r'inc\((\d+)\) *: (?:fatal )?error (C\d+): ([^\n]*)', log):
    ln = int(m.group(1)) - 1; k = bisect.bisect_right(idx, ln) - 1
    errs.setdefault(starts[k][1], []).append((ln + 1, m.group(2), m.group(3)[:60], L[ln].strip()[:110]))
for f, e in errs.items():
    print(f, len(e))
    for x in e[:5]: print('   ', x)
