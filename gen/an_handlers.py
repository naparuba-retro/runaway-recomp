import os as _os; ROOT = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))).replace(chr(92), '/'); BUILD = ROOT + '/build'; DATA = ROOT + '/data'; GEN = ROOT + '/gen'; SRC = ROOT + '/src'; GAME = 'C:/Games/Runaway - A Road Adventure'
import re, json, collections
t = open(DATA + '/decomp_labs.c', encoding='latin1').read()
parts = re.split(r'\n// ==== (FUN_[0-9a-f]+) @ ([0-9a-f]+)\n', t)
d = {parts[i]: parts[i + 2] for i in range(1, len(parts), 3)}
ev = json.load(open(BUILD + '/events.json'))
handlers = set(x['handler'] for v in ev.values() for x in v['events'].values())
c = collections.Counter(); ex = {}
for h in handlers:
    b = d.get(h, '')
    for m in re.finditer(r'\b(DAT_[0-9a-f]{8}) (==|!=) ([^ )]+)', b):
        n = m.group(1); a = int(n[4:], 16)
        if 0x9d4420 <= a < 0x9d4734: continue      # per-scene story flags
        c[n] += 1; ex.setdefault(n, (h, m.group(0)))
print(len(handlers), 'handlers')
for n, k in c.most_common(20): print(n, k, ex[n])
# item ownership checks: DAT_007a71xx
own = collections.Counter()
for h in handlers:
    for m in re.finditer(r'DAT_007a71([0-9a-f]{2})', d.get(h, '')): own[m.group(1)] += 1
print('ownership checks', sum(own.values()), 'in', len([h for h in handlers if 'DAT_007a71' in d.get(h, '')]), 'handlers')
