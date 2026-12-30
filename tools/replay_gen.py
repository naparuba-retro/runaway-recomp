"""Make build/replay.txt (input of the native build's replayer) from a recording of the original game.
Usage: python -I tools/replay_gen.py RECORDING T_START [T_END] [--room N]
 events: the game's own mouse position (game_mouse) and the buttons of the recording, times relative to T_START (ms).
 With --room N the native replayer starts its clock when the game is in room N with a hero (use T_START = first sample of control)."""
import gzip, json, sys, os
a = [x for i, x in enumerate(sys.argv[1:], 1) if not x.startswith('--') and not (i > 1 and sys.argv[i - 1] in ('--room', '--shots'))]; rec = a[0]; t0 = float(a[1]); t1 = float(a[2]) if len(a) > 2 else 1e9
room = None
if '--room' in sys.argv: room = int(sys.argv[sys.argv.index('--room') + 1])
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
rows = [json.loads(l) for l in gzip.open(os.path.join(root, 'recordings', rec, 'state.jsonl.gz'))]
out = []; gm = None; l = r = False
for q in rows:
    if q['t'] < t0 or q['t'] > t1 or 'game_mouse' not in q: continue
    ms = int(round((q['t'] - t0) * 1000)); x, y = q['game_mouse']
    if (x, y) != gm: out.append('%d m %d %d' % (ms, x, y)); gm = (x, y)
    if q['l'] != l: out.append('%d %s %d %d' % (ms, 'd' if q['l'] else 'u', x, y)); l = q['l']
    if q['r'] != r: out.append('%d %s %d %d' % (ms, 'D' if q['r'] else 'U', x, y)); r = q['r']
if '--shots' in sys.argv:
    step = int(sys.argv[sys.argv.index('--shots') + 1]); last_ms = max(int(x.split()[0]) for x in out) if out else 0
    out += ['%d p 0 0' % (s * 1000) for s in range(step, last_ms // 1000 + 1, step)]
    out.sort(key=lambda x: int(x.split()[0]))
open(os.path.join(root, 'build', 'replay.txt'), 'w').write(('@room %d\n' % room if room is not None else '') + '\n'.join(out) + '\n')
print(len(out), 'events')
