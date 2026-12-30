"""Turn the recorded clicks of recordings/chapitre1 into a script for runaway_sdl.exe --newgame --script, plus the inventory the
original had one second after each click, so a run can be compared with the recording.
Usage: python -I tools/replay.py [t_start] [t_end]  -> writes build/replay.txt (commands) and build/replay_expect.txt"""
import gzip, json, bisect, sys, os
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace(chr(92), '/')
t0 = float(sys.argv[1]) if len(sys.argv) > 1 else 580; t1 = float(sys.argv[2]) if len(sys.argv) > 2 else 1e9
ui = json.load(open(ROOT + '/build/replay_ui.json'))
rows = [json.loads(l) for l in gzip.open(ROOT + '/recordings/chapitre1/state.jsonl.gz', 'rt')]
ts = [r['t'] for r in rows]
cmds = ['nodrain 1', 'steps 300000', 'invids']; exp = []; pending = []; prev = False; last = None; side_opt = False
for r in rows:
    if r['l'] and not prev and t0 <= r['t'] <= t1:
        if last and abs(last['t'] - r['t']) < 0.7 and last['mx'] == r['mx'] and last['my'] == r['my'] and last.get('cursor') == r.get('cursor'): prev = True; continue
        last = r
        cur = r.get('cursor') or 0; held = r.get('held') or 0; mx, my = r['mx'], r['my']; gy = my - 84
        cam = (r.get('cam') or [0, 0])[0]; ids = r.get('inv') or []
        screen = ui.get(str(round(r['t'], 3)), False)           # a full-screen menu (inventory or options) is showing
        if my < 84:                                   # top bar: the bag opens the inventory screen, the other icon the options screen
            side_opt = mx >= 500; prev = True; continue
        if screen and side_opt: prev = True; continue
        if screen:
            n = len(ids); rws = 2 if n <= 8 else 3; cols = (n + rws - 1) // rws      # measured: 8 items 4x2, 14 items 5x3, 17-18 items 6x3
            col = (mx - (400 - cols * 48)) // 96; row = (my - (390 - rws * 48)) // 96; idx = row * cols + col
            if 0 <= col < cols and 0 <= row < rws and idx < n:
                iid = ids[idx]
                if held and iid == held: cmds.append('dropheld')
                elif held: cmds.append('combineid %d %d' % (held, iid))
                elif cur == 2: cmds.append('holdid %d' % iid)
                elif cur == 1: cmds.append('itemid %d 1' % iid)
                else: prev = True; continue
            else: prev = True; continue
        elif held and cur >= 50:
            cmds.append('clickuse %d %d %d %d' % (mx, gy, cam, held))
        else:
            if gy < 0 or gy > 599: prev = True; continue
            verb = cur if cur in (1, 2, 3, 4) else 0
            cmds.append('click %d %d %d %d' % (mx, gy, verb, cam))
        pending.append((r['t'], len(cmds)))
        cmds.append('WALK'); cmds.append('steps 200000'); cmds.append('invids')
        if os.environ.get('REPLAY_SHOTS') and len(pending) % int(os.environ['REPLAY_SHOTS']) == 0: cmds.append('shot s_%d.bmp' % int(r['t']))
        a = rows[min(bisect.bisect_left(ts, r['t'] + 1.0), len(rows) - 1)]
        exp.append('t=%.1f %s cur %d held %d screen %d  original inv: %s' % (r['t'], cmds[-2], cur, held, screen, ' '.join(map(str, a.get('inv') or []))))
    prev = r['l']
times = [t for t, _ in pending]
for k, (t, pos) in enumerate(pending):
    dt = (times[k + 1] - t) if k + 1 < len(times) else 5.0
    cmds[pos] = 'walk %d' % max(1, min(600, int(dt / 0.05)))
open(ROOT + '/build/replay.txt', 'w').write('; '.join(cmds))
open(ROOT + '/build/replay_expect.txt', 'w').write(chr(10).join(exp))
print(len(exp), 'commands')
