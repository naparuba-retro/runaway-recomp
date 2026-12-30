"""patchtxt.py: in-place text patches of data/pid/decomp*.c (data/ is not in git). usage from python: from patchtxt import patch"""
import os as _os; _REPO = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))).replace(chr(92), '/')
import re
FILES = ('data/pid/decomp.c', 'data/pid/decomp_labs.c')
def patch(name, subs, whole=None):
    for fn in FILES:
        s = open((_REPO + '/') + fn, encoding='latin1').read()
        m = re.search(r'(?ms)^// ==== ' + name + r' @ (\w+)\n(.*?)(?=^// ==== |\Z)', s)
        if not m: continue
        b = m.group(2) if whole is None else whole
        for a, c in subs:
            if a not in b: print('MISSING', name, a[:60])
            b = b.replace(a, c)
        s = s[:m.start(2)] + b + s[m.end(2):]
        open((_REPO + '/') + fn, 'w', encoding='latin1', newline='').write(s); return True
    print('NO FUNCTION', name); return False
def get(name):
    for fn in FILES:
        s = open((_REPO + '/') + fn, encoding='latin1').read()
        m = re.search(r'(?ms)^// ==== ' + name + r' @ (\w+)\n(.*?)(?=^// ==== |\Z)', s)
        if m: return m.group(2)
