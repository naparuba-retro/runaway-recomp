"""Audit: functions whose callers pass more arguments than the decompiled definition declares (Ghidra lost parameters).
python -I tools/experiments/audit_args.py  ->  list (name, declared, max passed, #call sites)"""
import os as _os; _REPO = _os.path.dirname(_os.path.dirname(_os.path.dirname(_os.path.abspath(__file__)))).replace(chr(92), '/')
import re, collections, sys
txt = open((_REPO + '/data/pid/decomp.c'), encoding='latin1').read() + open((_REPO + '/data/pid/decomp_labs.c'), encoding='latin1').read()
decl = {}
for m in re.finditer(r'(?m)^[A-Za-z_][\w \*]*?\s+(?:__\w+\s+)?\n?(FUN_[0-9a-f]{8})\(([^)]*)\)\s*\n', txt):
    p = m.group(2).strip(); decl.setdefault(m.group(1), 0 if p in ('', 'void') else p.count(',') + 1)
def nargs(s, i):
    d = 1; n = 0; any_ = False; j = i
    while j < len(s) and d:
        c = s[j]
        if c == '(': d += 1
        elif c == ')': d -= 1
        elif c == ',' and d == 1: n += 1
        elif not c.isspace() and d == 1: any_ = True
        j += 1
    return (n + 1) if any_ else 0
mx = collections.defaultdict(int); cnt = collections.Counter(); cnts = collections.defaultdict(collections.Counter)
for m in re.finditer(r'(?<![\w])(FUN_[0-9a-f]{8})\(', txt):
    # skip definitions (line starts the identifier) and prototypes
    ls = txt.rfind('\n', 0, m.start()) + 1
    if txt[ls:m.start()].strip() == '' : continue
    seg = txt[m.end():txt.find(')', m.end())].strip()
    if seg == 'void': continue
    n = nargs(txt, m.end()); mx[m.group(1)] = max(mx[m.group(1)], n); cnt[m.group(1)] += 1; cnts[m.group(1)][n] += 1
bad = [(f, decl.get(f), mx[f], cnt[f], dict(cnts[f])) for f in mx if f in decl and mx[f] > decl[f]]
bad.sort()
for b in bad: print(*b)
print(len(bad), 'suspicious of', len(decl), file=sys.stderr)
