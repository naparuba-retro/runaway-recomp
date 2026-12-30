"""Compare a native replay run with the recording of the original: python -I tools/replay_compare.py LOG [T_START=15.7] [RECORDING=chapitre1]
LOG = stdout of runaway_native.exe during a replay (lines "S ms room hx hy heading frame camx camy gmx gmy held cursor scale")."""
import gzip, json, sys, os
log = sys.argv[1]; t0 = float(sys.argv[2]) if len(sys.argv) > 2 else 15.7; rec = sys.argv[3] if len(sys.argv) > 3 else 'chapitre1'
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
rows = [json.loads(l) for l in gzip.open(os.path.join(root, 'recordings', rec, 'state.jsonl.gz'))]
rows = [r for r in rows if 'hero' in r and 'room' in r and 'game_mouse' in r]
ts = [r['t'] for r in rows]
import bisect
def at(t):
    i = bisect.bisect_left(ts, t); i = min(i, len(rows) - 1)
    if i and abs(ts[i - 1] - t) < abs(ts[i] - t): i -= 1
    return rows[i]
ours = []
for l in open(log, errors='replace'):
    if l.startswith('S '):
        v = l.split()
        if len(v) >= 14: ours.append(dict(ms=int(v[1]), room=int(v[2]), hx=int(v[3]), hy=int(v[4]), head=int(v[5]), frame=int(v[6]), cam=(int(v[7]), int(v[8])), held=int(v[11]), cur=int(v[12]), sc=int(v[13])))
print(len(ours), 'samples, last at %.1f s' % (ours[-1]['ms'] / 1000 if ours else 0))
# room timeline
def tl(seq):
    out = []; prev = None
    for t, r in seq:
        if r != prev: out.append((t, r)); prev = r
    return out
a = tl((o['ms'] / 1000, o['room']) for o in ours); b = tl((r['t'] - t0, r['room']) for r in rows if r['t'] >= t0 and r['t'] - t0 <= (ours[-1]['ms'] / 1000 if ours else 0))
print('room timeline  ours | original'); 
for i in range(max(len(a), len(b))):
    x = a[i] if i < len(a) else None; y = b[i] if i < len(b) else None
    print('  %-22s | %s' % (('%.1f s room %d' % x) if x else '-', ('%.1f s room %d' % y) if y else '-'))
# hero/camera/held/cursor differences in the same room; the original sample nearest in time, after a best constant shift (-0.6..0.6 s) that absorbs the start offset
fields = [('hx', lambda r: r['hero']['x']), ('hy', lambda r: r['hero']['y']), ('head', lambda r: r['hero']['heading']), ('frame', lambda r: r['hero']['frame']), ('camx', lambda r: r['cam'][0]), ('held', lambda r: r['held']), ('cur', lambda r: r['cursor']), ('sc', lambda r: r['hero']['scale'])]
def run(shift):
    first = {}; cnt = {k: 0 for k, _ in fields}; n = 0
    for o in ours:
        r = at(t0 + o['ms'] / 1000 + shift)
        if r['room'] != o['room'] or not o['hx']: continue
        n += 1; vals = dict(hx=o['hx'], hy=o['hy'], head=o['head'], frame=o['frame'], camx=o['cam'][0], held=o['held'], cur=o['cur'], sc=o['sc'])
        for k, f in fields:
            if vals[k] != f(r): cnt[k] += 1; first.setdefault(k, (o['ms'] / 1000, vals[k], f(r)))
    return n, cnt, first
best = min(((sum(run(sh / 100)[1].values()), sh / 100) for sh in range(-60, 61, 4)))
n, cnt, first = run(best[1])
print('best time shift: %+.2f s (ours is ahead of the original by that much)' % best[1] if best[1] else 'no time shift')
print('compared', n, 'samples in the same room')
for k, _ in fields: print('  %-5s differing samples: %d' % (k, cnt[k]), ('first at %.1f s ours=%s orig=%s' % first[k]) if k in first else '')
