"""Path-level comparison of a native replay with the recording (no timing): python -I tools/replay_paths.py LOG T0 [RECORDING]
Event streams (per run): room changes, hero resting points (x, y, heading after >= 0.5 s without moving), walk paths (distinct hero positions
in order, between rests), changes of the story flags (without the timer-like bytes), held item. The two streams are aligned with difflib."""
import gzip, json, sys, os, difflib
log = sys.argv[1]; t0 = float(sys.argv[2]); rec = sys.argv[3] if len(sys.argv) > 3 else 'chapitre1'
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TIMER = {0x45, 0x46, 0x47, 0x4e, 0x4f, 0x94, 0x95, 0xf4, 0xf5}      # flag bytes that are clocks (differ between any two runs)
rows = [json.loads(l) for l in gzip.open(os.path.join(root, 'recordings', rec, 'state.jsonl.gz'))]
rows = [r for r in rows if 'hero' in r and 'room' in r and r['t'] >= t0]
orig = [dict(t=r['t'] - t0, room=r['room'], x=r['hero']['x'], y=r['hero']['y'], h=r['hero']['heading'], held=r['held'], flags=bytes.fromhex(r['flags']) if 'flags' in r else None) for r in rows]
ours = []; fl = None
for l in open(log, errors='replace'):
    v = l.split()
    if l.startswith('F ') and len(v) == 3: fl = bytes.fromhex(v[2])
    elif l.startswith('S ') and len(v) >= 14: ours.append(dict(t=int(v[1]) / 1000, room=int(v[2]), x=int(v[3]), y=int(v[4]), h=int(v[5]), held=int(v[11]), flags=fl))
tmax = ours[-1]['t'] if ours else 0; orig = [o for o in orig if o['t'] <= tmax]
def events(seq):
    ev = []; room = None; held = None; fl = None; pos = None; still = 0.0; last_t = None; walk = []; rested = None
    for s in seq:
        if s['room'] != room: ev.append(('room', s['room'])); room = s['room']; walk = []; pos = None; rested = None
        if s['held'] != held: ev.append(('held', s['held'])); held = s['held']
        if s['flags'] is not None:
            if fl is not None:
                for i in range(256):
                    if s['flags'][i] != fl[i] and i not in TIMER: ev.append(('flag', 0x9d4400 + i, s['flags'][i]))
            fl = s['flags']
        p = (s['x'], s['y'], s['h'])
        if not s['x']: continue
        if p != pos:
            if not walk or walk[-1][:2] != p[:2]: walk.append(p)
            pos = p; still = s['t']; rested = None
        elif rested != p and s['t'] - still >= 0.5:
            rested = p
            if len(walk) > 1: ev.append(('walk', tuple(sorted(set((w[0] // 8, w[1] // 8) for w in walk)))[:0] or (walk[0][:2], walk[-1][:2])))
            ev.append(('rest', p)); walk = [p]
    return ev
a = events(ours); b = events(orig)
print('events: ours %d, original %d (first %.0f s)' % (len(a), len(b), tmax))
sm = difflib.SequenceMatcher(None, a, b, autojunk=False)
print('similarity %.3f' % sm.ratio())
for tag, i1, i2, j1, j2 in sm.get_opcodes():
    if tag != 'equal': print(tag, 'ours', a[i1:i2][:6], '| orig', b[j1:j2][:6])
