"""Object script built only from the original recording (no reference run needed).
Usage: python -I tools/obj_script_orig.py T0 T1 [out=build/objscript.txt]
Every recorded left press becomes: idle wait, then 'o 0 VERB px py' (click whatever hotspot is under the recorded pixel, after selecting the
recorded cursor verb) or 'c px py' for walking/neutral clicks; two quick presses at the same place = one double click (O / C);
room changes of the original become 'w ROOM' waits. Right clicks are not replayed (the verb is selected from the recorded cursor)."""
import gzip, json, bisect, sys
t0 = float(sys.argv[1]); t1 = float(sys.argv[2]); out = 'build/objscript.txt'
for a in sys.argv[3:]:
    if a.startswith('out='): out = a[4:]
rec = [json.loads(l) for l in gzip.open('recordings/chapitre1/state.jsonl.gz')]
rec = [r for r in rec if 'cursor' in r and 'room' in r]; ts = [r['t'] for r in rec]
def at(t): return rec[min(bisect.bisect_left(ts, t), len(rec) - 1)]
# left presses = rising edges of 'l' within [t0, t1]
presses = []; prev = False
for r in rec:
    if r['t'] < t0: prev = r['l']; continue
    if r['t'] > t1: break
    if r['l'] and not prev:
        s = at(r['t'] - 0.04)                                # state just before the press (cursor/held at the moment of the click)
        presses.append((r['t'], r['mx'], r['my'], s['cursor'], s['held'], r['room']))
    prev = r['l']
second = set(); paired = set(); lp = None
for k, (t, x, y, cur, held, room) in enumerate(presses):
    if lp is not None and t - presses[lp][0] <= 0.6 and (x, y) == (presses[lp][1], presses[lp][2]) and lp not in paired:
        paired.add(lp); second.add(k); lp = None
    else: lp = k
res = []
for k, (t, x, y, cur, held, room) in enumerate(presses):
    if k in second: continue
    ms = int((t - t0) * 1000)
    res.append((ms - 1, 'i', 500, 0))
    dbl = k in paired
    if held == 0 and cur >= 2: res.append((ms, 'O' if dbl else 'o', 0, cur, x, y))
    else: res.append((ms, 'C' if dbl else 'c', x, y))
prev = None
for r in rec:
    if r['t'] < t0: prev = r['room']; continue
    if r['t'] > t1: break
    if r['room'] != prev:
        if prev is not None: res.append((int((r['t'] - t0) * 1000) - 1, 'w', r['room'], 40))
        prev = r['room']
res.sort(key=lambda r: (r[0], {'i': 0, 'w': 1}.get(r[1], 2)))
first = at(t0)['room']
with open(out, 'w') as f:
    f.write('@room %d\n' % first)
    for r in res: f.write(' '.join(str(v) for v in r) + chr(10))
    f.write('%d m 512 384\n' % (int((t1 - t0) * 1000) + 200000))
print('%d presses (%d double), %d room waits -> %s' % (len(presses) - len(second), len(paired), sum(1 for r in res if r[1] == 'w'), out))
