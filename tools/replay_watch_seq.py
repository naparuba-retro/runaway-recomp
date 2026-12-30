# Usage: python -I tools/replay_watch_seq.py LOG T0
# Object scripts do not follow the original clock: compare the SEQUENCE of rooms instead, and stop on WAITFAIL / OBJFAIL.
import gzip, json, sys, time, subprocess, os
log, t0 = sys.argv[1], float(sys.argv[2])
rows = [json.loads(l) for l in gzip.open('recordings/chapitre1/state.jsonl.gz')]
seq = []
for r in rows:
    if 'room' in r and r['t'] >= t0 and (not seq or seq[-1] != r['room']): seq.append(r['room'])
while not os.path.exists(log): time.sleep(1)
f = open(log, errors='replace'); pos = 0; bad = None
def kill(msg):
    print(msg); subprocess.run(['taskkill', '/F', '/IM', 'runaway_native.exe'], capture_output=True)
while True:
    l = f.readline()
    if not l: time.sleep(0.5); continue
    if 'REPLAY done' in l or 'CRASH code' in l: print(l.strip()); break
    if l.startswith('WAITFAIL') or l.startswith('OBJFAIL') or l.startswith('VERBFAIL'): kill('STOP: ' + l.strip()); break
    if l.startswith('S '):
        v = l.split()
        if len(v) < 14: continue                      # truncated line (log flush race)
        try: room = int(v[2])
        except (ValueError, IndexError): continue
        if pos < len(seq) and room == seq[pos]: continue
        if pos + 1 < len(seq) and room == seq[pos + 1]: pos += 1; print('room', room, 'at', v[1]); continue
        kill('DIVERGED: room %d at %s ms, expected %s then %s' % (room, v[1], seq[pos], seq[pos + 1] if pos + 1 < len(seq) else '-')); break
