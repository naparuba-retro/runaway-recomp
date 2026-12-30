"""Run one short segment of the scripted replay and compare it with the original recording.
Usage: python -I tools/segment.py END_SECONDS [LOGNAME]   (needs build/script.txt and build/objscript.txt)
The game is started quietly (not shown) and killed once the replay clock passes END."""
import os as _os; _REPO = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))).replace(chr(92), '/')
import gzip, json, os, subprocess, sys, time, bisect

ROOT = (_REPO + '/')
T0 = 580.0
end = float(sys.argv[1]); name = sys.argv[2] if len(sys.argv) > 2 else 'seg'
log = ROOT + 'build/%s.txt' % name


game = None


def kill():
    if game: game.kill()      # only the game this script started



def samples():
    out = []
    for l in open(log, errors='replace'):
        v = l.split()
        if len(v) > 14 and v[0] == 'S':
            out.append((int(v[1]), int(v[2]), int(v[3]), int(v[4])))
    return out


kill(); time.sleep(1)
# quiet launch: minimized, never activated, no display switch (no tools/launch_live.ps1) so the user can keep working
si = subprocess.STARTUPINFO(); si.dwFlags = subprocess.STARTF_USESHOWWINDOW; si.wShowWindow = 7   # SW_SHOWMINNOACTIVE
with open(log, 'w') as out:
    game = subprocess.Popen([ROOT + 'build/runaway_native.exe'], cwd='C:/Games/Runaway - A Road Adventure', stdout=out, stderr=subprocess.STDOUT, startupinfo=si, env=dict(os.environ, NATIVE_QUIET='1'))
deadline = time.time() + end + 90
try:
    while time.time() < deadline:
        time.sleep(2)
        s = samples()
        if s and s[-1][0] >= end * 1000: break
        if game.poll() is not None: break
        if 'WAITFAIL' in open(log, errors='replace').read(): break
finally:
    kill()

rows = [json.loads(l) for l in gzip.open(ROOT + 'recordings/chapitre1/state.jsonl.gz', 'rt')]
ts = [r['t'] - T0 for r in rows]
s = samples()
if not s: sys.exit('no sample: the replay never started (%s)' % log)
bad = None; spans = []
for ms, room, x, y in s:
    t = ms / 1000
    near = rows[bisect.bisect_left(ts, t - 0.6):bisect.bisect_right(ts, t + 0.6)]
    if any(r['room'] == room and abs(r['hero']['x'] - x) <= 25 and abs(r['hero']['y'] - y) <= 25 for r in near):
        if bad and t - bad[0] > 1.5: spans.append(bad + (t,))
        bad = None
    elif bad is None: bad = (t, room, x, y)
if bad and s[-1][0] / 1000 - bad[0] > 1.5: spans.append(bad + (s[-1][0] / 1000,))
print('replayed %.1f s, %d period(s) away from the original' % (s[-1][0] / 1000, len(spans)))
for t, room, x, y, t2 in spans[:8]:
    r = rows[bisect.bisect_left(ts, t)]
    print('  %.1f-%.1f s: native room %d hero %d,%d | original room %d hero %d,%d' % (t, t2, room, x, y, r['room'], r['hero']['x'], r['hero']['y']))
inv = []
for l in open(log, errors='replace'):
    v = l.split()
    if v and v[0] == 'INV': inv.append((int(v[1]) / 1000, [int(a) for a in v[2:]]))
orig = []
for r, t in zip(rows, ts):
    if 0 <= t <= s[-1][0] / 1000 and 'inv' in r and (not orig or r['inv'] != orig[-1][1]): orig.append((t, r['inv']))
print('inventory original:', orig[-1][1] if orig else None)
print('inventory native  :', inv[-1][1] if inv else None)
