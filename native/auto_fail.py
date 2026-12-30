"""Compile the whole native TU; every function with a compile error is added to native/failing.txt (it becomes a logging stub), regenerate, repeat.
   python -I native/auto_fail.py"""
import os as _os; _REPO = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))).replace(chr(92), '/')
import re, bisect, subprocess, sys
ROOT = (_REPO)
for it in range(150):
    out = subprocess.run([sys.executable, '-I', ROOT + '/gen/gen_native.py'], capture_output=True, text=True).stdout.strip().splitlines()[-1]
    subprocess.run([sys.executable, '-I', ROOT + '/native/build_native.py'], capture_output=True, text=True)
    log = open(ROOT + '/build/native_build.log', encoding='cp850', errors='replace').read()
    L = open(ROOT + '/build/native_all.inc', encoding='latin1').read().split(chr(10))
    starts = [(i, re.match(r'int (FUN_\w+)', l).group(1)) for i, l in enumerate(L) if re.match(r'int FUN_[0-9a-f]{8}\(', l)]; idx = [s[0] for s in starts]
    bad = set(); other = 0
    for m in re.finditer(r'inc\((\d+)\) *: (?:fatal )?error (C\d+)', log):
        ln = int(m.group(1)) - 1; k = bisect.bisect_right(idx, ln) - 1
        if k >= 0 and ln < (idx[k + 1] if k + 1 < len(idx) else 10**9): bad.add(starts[k][1])
    errs = len(re.findall(r' error C', log))
    print('iteration', it, 'errors', errs, 'functions', len(bad), flush=True)
    if not errs: break
    if not bad: print(log[:1500]); break
    f = set(open(ROOT + '/native/failing.txt').read().split()) | bad
    open(ROOT + '/native/failing.txt', 'w').write(chr(10).join(sorted(f)) + chr(10))
