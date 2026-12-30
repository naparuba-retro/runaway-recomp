"""Which functions run in a scenario (COV lines of a native run) and which of them the differential oracle can test (gen/gen_diff.py eligibility).
python -I tools/experiments/oracle_cov.py LOG   -> counts and, per untestable function, the reason (first impure token / impure callee)."""
import os as _os; _REPO = _os.path.dirname(_os.path.dirname(_os.path.dirname(_os.path.abspath(__file__)))).replace(chr(92), '/')
import re, sys, bisect, collections
sys.path.insert(0, (_REPO + '/gen')); import gen_diff as gd
syms = []
for l in open((_REPO + '/build/native_game.map')):
    m = re.match(r'\s*0001:([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s', l)
    if m: syms.append((int(m.group(3), 16), m.group(2).lstrip('_')))
syms.sort(); ad = [a for a, _ in syms]
def name(t):
    i = bisect.bisect_right(ad, t) - 1; n = syms[i][1]
    return re.sub(r'_impl$', '', n)
called = collections.Counter()
for l in open(sys.argv[1], errors='replace'):
    if l.startswith('COV '): called[name(int(l.split()[1], 16))] += 1
res = open((_REPO + '/build/native_all.inc'), encoding='latin1').read()
el = gd.eligible(res)
bodies = {}
for m in re.finditer(r'(?ms)^int (?:__stdcall )?(FUN_[0-9a-f]{8})\(([^)]*)\)\n(.*?)(?=^int (?:__stdcall )?(?:thunk_)?FUN_[0-9a-f]{8}\(|\Z)', res): bodies.setdefault(m.group(1), m.group(3))
fun = [f for f in called if f.startswith('FUN_')]
ok = [f for f in fun if f in el]; bad = [f for f in fun if f not in el]
print('functions that ran: %d (FUN_*), testable: %d, not testable: %d, other symbols: %d' % (len(fun), len(ok), len(bad), len(called) - len(fun)))
reasons = collections.Counter(); detail = {}
for f in bad:
    b = bodies.get(f, '')
    m = gd.IMPURE.search(b)
    if f in gd.ALLOW or f in gd.FORCE: r = 'forced'
    elif not b: r = 'no body (original code / stub)'
    elif m: r = 'impure: ' + m.group(0)[:24]
    else:
        cs = [c for c in gd.CALL.findall(b) if c != f and (c not in bodies or c not in el)]
        r = 'callee: ' + (cs[0] if cs else '?')
    reasons[r.split(':')[0] + (':' + r.split(':')[1].strip() if r.startswith('impure') else '')] += 1; detail[f] = r
for r, n in reasons.most_common(25): print('  %3d  %s' % (n, r))
print('not testable, by reason:')
for f in sorted(bad): print('  ', f, detail[f])
