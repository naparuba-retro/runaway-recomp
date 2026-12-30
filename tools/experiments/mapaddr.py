"""Which function of build/native_game.dll is at an address: python -I tools/experiments/mapaddr.py 20005B29"""
import os as _os; _REPO = _os.path.dirname(_os.path.dirname(_os.path.dirname(_os.path.abspath(__file__)))).replace(chr(92), '/')
import re, sys
t = int(sys.argv[1], 16); best = None
for l in open((_REPO + '/build/native_game.map')):
    m = re.match(r'\s*0001:([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s', l)
    if m:
        a = int(m.group(3), 16)
        if a <= t and (best is None or a > best[0]): best = (a, m.group(2))
print(hex(best[0]), best[1], '+', hex(t - best[0]))
