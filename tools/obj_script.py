"""Turn a recorded replay (build/replay.txt) into an object script (build/objscript.txt).
Usage: python -I tools/obj_script.py LOG [OUT]
LOG = log of a run that followed the original well (needs 'PRESS ms x y obj= cur= held= room=' and 'S ...' lines).
Output events (replayer): 'o ID VERB' click the object ID (after selecting verb/cursor VERB), 'c X Y' click at a pixel (floor),
'w ROOM T' wait for room (T s timeout), 'i MS' wait until the hero stands still MS ms."""
import re, sys
args = sys.argv[1:]; out = 'build/objscript.txt'
logs = []
for a in args:
    if a.startswith('out='): out = a[4:]
    else: logs.append(a)
import gzip, json, bisect
rec = [json.loads(l) for l in gzip.open('recordings/chapitre1/state.jsonl.gz')]
rec = [r for r in rec if 'cursor' in r]; rts = [r['t'] for r in rec]
T0 = 580.0
def orig_cursor(ms): return rec[min(bisect.bisect_left(rts, T0 + ms / 1000), len(rec) - 1)]['cursor']
press = {}
rooms = {}   # room -> first ms seen in any log
for log in logs:
    prev = None
    for l in open(log, errors='replace'):
        if l.startswith('PRESS '):
            m = re.match(r'PRESS (\d+) (\d+) (\d+) obj=(\d+) cur=(\d+) held=(\d+) room=(\d+)', l)
            if m:
                ms = int(m.group(1)); t = tuple(int(x) for x in m.groups()[1:])
                ok = t[3] == orig_cursor(ms)         # our run was in the same state as the original at this press
                if ms not in press or (ok and not press[ms][0]): press[ms] = (ok, t)
        elif l.startswith('S '):
            v = l.split()
            if len(v) > 3:
                try: ms, room = int(v[1]), int(v[2])
                except ValueError: continue
                if room != prev:
                    if prev is not None and room not in rooms: rooms[room] = ms
                    prev = room
def hero_still(ms):                                   # only wait for the hero where the original player did (clicks while walking stay as they are)
    import gzip, json
    global _rows
    if '_rows' not in globals(): _rows = [json.loads(l) for l in gzip.open('recordings/chapitre1/state.jsonl.gz', 'rt')]
    return len({(r['hero']['x'], r['hero']['y']) for r in _rows if ms / 1000 - 0.5 <= r['t'] - 580 <= ms / 1000}) <= 1
ev = []; header = []
for l in open('build/replay.txt'):
    l = l.strip()
    if not l: continue
    if l.startswith('@'): header.append(l); continue
    f = l.split()
    ev.append((int(f[0]), f[1], int(f[2]) if len(f) > 2 else 0, int(f[3]) if len(f) > 3 else 0))
res = []; skip_u = False; last_ms = max(m for m, *_ in ev)
last_press = None; paired = set(); second = set(); gap = {}
_lp = None
for ms, a, x, y in ev:                                   # pre-pass: two quick presses at the same place = one double click
    if a == 'd':
        if _lp and ms - _lp[0] <= 600 and (x, y) == _lp[1] and _lp[0] not in paired:
            paired.add(_lp[0]); second.add(ms); gap[_lp[0]] = ms - _lp[0]; _lp = None
        else: _lp = (ms, (x, y))
for ms, a, x, y in ev:
    if a == 'd':
        if ms in second: continue
        pe = press.get(ms)
        if pe is None: continue                       # replay stopped before this press
        p = pe[1]
        px, py, obj, cur, held, room = p
        if not pe[0]: obj = 0                         # state differed from the original here: no trusted object id, keep the pixel
        if hero_still(ms): res.append((ms - 1, 'i', 500, 0))                       # wait for the hero to stand still before the next action
        if obj > 0 and cur != 1: res.append((ms, 'O' if ms in paired else 'o', obj, 0 if held else cur, px, py) + ((gap[ms],) if ms in paired else ()))
        else: res.append((ms, 'C' if ms in paired else 'c', px, py) + ((0, 0, gap[ms]) if ms in paired else ()))
for room, rms in sorted(rooms.items(), key=lambda kv: kv[1]):
    # the transition follows the press before it
    res.append((rms - 1, 'w', room, 30))
res.sort(key=lambda r: (r[0], {'i': 0, 'w': 1}.get(r[1], 2)))
# drop duplicate consecutive double-click presses (same object within 600 ms): keep both, the game treats them as two clicks
with open(out, 'w') as f:
    for h in header: f.write(h + '\n')
    for r in res: f.write(' '.join(str(v) for v in r) + chr(10))
    f.write('%d m 512 384\n' % (last_ms + 200000))
print('%d object/click steps, %d room waits -> %s' % (sum(1 for r in res if r[1] in 'ocOC'), sum(1 for r in res if r[1] == 'w'), out))
