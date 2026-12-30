# Usage: python -I tools/replay_watch.py LOG T0 [grace_s=8]
# Tails the replay log, compares the room with the original recording; kills runaway_native.exe when it differs for > grace seconds.
import gzip, json, bisect, sys, time, subprocess, os
log, t0 = sys.argv[1], float(sys.argv[2]); grace = float(sys.argv[3]) if len(sys.argv) > 3 else 8
rows = [json.loads(l) for l in gzip.open('recordings/chapitre1/state.jsonl.gz')]
rows = [r for r in rows if 'room' in r]; ts = [r['t'] for r in rows]
def orig_room(ms):
    return rows[min(bisect.bisect_left(ts, t0 + ms / 1000), len(rows) - 1)]['room']
pos = 0; bad_since = None
while not os.path.exists(log): time.sleep(1)
f = open(log, errors='replace')
while True:
    l = f.readline()
    if not l:
        time.sleep(0.5); continue
    if 'REPLAY done' in l or 'CRASH code' in l:
        print(l.strip()); break
    if not l.startswith('S '): continue
    v = l.split()
    if len(v) < 14: continue
    try: ms = int(v[1]); room = int(v[2])
    except: continue
    # allow +-3 s of timing slack: ok if room matches original anywhere in the window
    ok = any(orig_room(ms + d) == room for d in (-3000, 0, 3000))
    if ok: bad_since = None
    elif bad_since is None: bad_since = ms
    elif ms - bad_since > grace * 1000:
        print('DIVERGED at replay %.1fs: ours room %d, original %d -> killing' % (ms / 1000, room, orig_room(ms)))
        subprocess.run(['taskkill', '/F', '/IM', 'runaway_native.exe'], capture_output=True); break
