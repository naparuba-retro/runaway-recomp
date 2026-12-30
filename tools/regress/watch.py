"""Run the port against the recording and STOP at the first divergence, so that each iteration costs minutes instead of 25.
Usage:
  python -I tools/regress/watch.py              # run the port in real time and kill it at the first divergence
  python -I tools/regress/watch.py --log FILE   # no run: look for the first divergence in an existing state log (build/run_state.jsonl)
  python -I tools/regress/watch.py --frames FILE # no run: the same for the pictures of an earlier run (build/frames.raw)
  --no-images                                    # state only
  --from SEC                                     # jump: replay the first SEC seconds at once (virtual clock), compare pictures only after
Divergence = (seconds after the start of the game, port t == recording t - T0):
  room       the port enters a room the original did not enter next, or more than ROOM_SLACK s apart
  hero       in the same room, both visible, the nearest original position within +-SLACK s is farther than HERO_PX for HERO_N seconds
  heading    same room, both idle (frame 0), no original heading equal to the port's within +-SLACK s for HEAD_N seconds
  inventory  the port's inventory equals none of the original's inventories within +-SLACK s for INV_N seconds
  image      the picture (256x192 grey, 5 fps) is farther than IMG_ERR from every original frame within +-1 s for 2 s
  animation  an area that moves in the original (frame differences over 1 s) stays still in the port for 3 s: lips, hands, sprites
It prints what differed, writes docs/DIVERGENCE.md and a side-by-side picture build/compare/divergence.png (when a video was recorded)."""
import gzip, io, json, os, subprocess, sys, time
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace(chr(92), '/')
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_timeline
T0 = make_timeline.T0
ROOM_SLACK, SLACK, HERO_PX, HERO_N, HEAD_N, INV_N = 12.0, 2.0, 60, 3, 4, 3
IMG_ERR, IMG_N = 14.0, 10            # mean grey error (0-255) against the best original frame within +-1 s, for IMG_N frames (2 s)
ACT_HI, ACT_LO, ACT_N = 2.5, 0.25, 3 # animation: a block moves in the original (sum of frame differences over 1 s) and stays still in the port, for ACT_N seconds
FW, FH = 256, 192
ORIG_UNUSABLE = [(408.4, 416.4)]       # the recorded game window was minimised (alt-tab): the original's frames show the desktop
B = ROOT + '/build'

def load_rec():
    rows = [json.loads(l) for l in gzip.open(ROOT + '/recordings/chapitre1/state.jsonl.gz', 'rt')]
    return [dict(r, t=r['t'] - T0) for r in rows if r['t'] >= T0 and 'room' in r]

class Checker:
    def __init__(self, rec):
        self.rec = rec; self.ts = [r['t'] for r in rec]
        self.rooms = []                       # the original's distinct rooms in order, with first-entry time
        for r in rec:
            if not self.rooms or self.rooms[-1][0] != r['room']: self.rooms.append((r['room'], r['t']))
        self.k = 0                            # index of the original room the port is expected to be in
        self.bad = {'hero': 0, 'heading': 0, 'inv': 0}; self.last_sec = -1; self.port_room = None

    def window(self, t):
        import bisect
        a = bisect.bisect_left(self.ts, t - SLACK); b = bisect.bisect_right(self.ts, t + SLACK)
        return self.rec[a:b] or [self.rec[min(a, len(self.rec) - 1)]]

    def feed(self, p):
        """p = one state line of the port; returns None or (kind, text, t)"""
        t = p['t']
        if p['room'] != self.port_room:       # the port changed room
            self.port_room = p['room']
            seq = [r for r, _ in self.rooms]
            # the port may legitimately report room numbers the original passes through; it must follow the original's order
            if self.k + 1 < len(seq) and p['room'] == seq[self.k + 1]: self.k += 1
            elif p['room'] != seq[self.k]:
                known = [i for i, r in enumerate(seq) if r == p['room']]
                if p['room'] != 2060 or t > 1:   # 2060 is the value of the room variable before the game starts
                    return ('room', 'the port is in room %s at %.1f s; the original was in %s and goes to %s next' % (p['room'], t, seq[self.k], seq[self.k + 1] if self.k + 1 < len(seq) else '-'), t)
            if p['room'] == seq[self.k] and abs(t - self.rooms[self.k][1]) > ROOM_SLACK:
                return ('room', 'room %s entered at %.1f s by the port, %.1f s in the original (%+.1f s)' % (p['room'], t, self.rooms[self.k][1], t - self.rooms[self.k][1]), t)
        # the original having left the expected room long ago and the port still in the old one
        if self.k + 1 < len(self.rooms) and t > self.rooms[self.k + 1][1] + ROOM_SLACK and self.port_room == self.rooms[self.k][0]:
            return ('room', 'at %.1f s the original entered room %s at %.1f s; the port is still in room %s' % (t, self.rooms[self.k + 1][0], self.rooms[self.k + 1][1], self.port_room), t)
        sec = int(t)
        if sec == self.last_sec: return None
        self.last_sec = sec
        w = [r for r in self.window(t) if r['room'] == p['room']]
        ph = p.get('hero') or {}
        if w and ph.get('scale', 0) > 0:
            vis = [r for r in w if (r.get('hero') or {}).get('scale', 0) > 0]
            if vis:
                d = min(abs(r['hero']['x'] - ph['x']) + abs(r['hero']['y'] - ph['y']) for r in vis)
                self.bad['hero'] = self.bad['hero'] + 1 if d > HERO_PX else 0
                if self.bad['hero'] >= HERO_N:
                    o = min(vis, key=lambda r: abs(r['hero']['x'] - ph['x']) + abs(r['hero']['y'] - ph['y']))['hero']
                    return ('hero', 'at %.1f s in room %s the hero is at (%d,%d) in the port, nearest original (%d,%d) within +-%.0f s (%d px away)' % (t, p['room'], ph['x'], ph['y'], o['x'], o['y'], SLACK, d), t)
                if ph.get('frame') == 0:
                    idle = [r for r in vis if r['hero'].get('frame') == 0]
                    if idle:
                        ok = any(r['hero']['heading'] == ph['heading'] for r in idle)
                        self.bad['heading'] = 0 if ok else self.bad['heading'] + 1
                        if self.bad['heading'] >= HEAD_N:
                            return ('heading', 'at %.1f s the hero stands facing %d in the port; the original faces %s' % (t, ph['heading'], sorted({r['hero']['heading'] for r in idle})), t)
        inv = sorted(p.get('inv') or [])
        if w:
            ok = any(sorted(r.get('inv') or []) == inv for r in w)
            self.bad['inv'] = 0 if ok else self.bad['inv'] + 1
            if self.bad['inv'] >= INV_N:
                return ('inventory', 'at %.1f s the port carries %s; the original %s' % (t, inv, sorted(w[len(w) // 2].get('inv') or [])), t)
        return None

def original_frames():
    """The original's picture at 5 fps, 256x192 grey, cached in build/orig_256.raw (T0 .. T0 + 1500 s)."""
    import numpy as np
    raw = B + '/orig_256.raw'; src = ROOT + '/recordings/chapitre1/screen.mp4'
    if not os.path.exists(src): src = ROOT + '/recordings/chapitre1/screen_small.mp4'
    if not os.path.exists(raw) or os.path.getmtime(raw) < os.path.getmtime(src):
        print('extracting the original frames (once, a few minutes)...', flush=True)
        subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-ss', str(T0), '-i', src, '-t', '1500', '-vf', 'fps=5,scale=%d:%d,format=gray' % (FW, FH), '-f', 'rawvideo', raw])
    n = os.path.getsize(raw) // (FW * FH)
    return np.memmap(raw, dtype=np.uint8, mode='r', shape=(n, FH, FW))

class ImageChecker:
    """Live comparison of the port's pictures (build/frames.raw, 5 fps) with the original's."""
    def __init__(self, start_k=0):
        import numpy as np
        self.np = np; self.O = original_frames(); self.P = [None] * start_k; self.start_k = start_k; self.bad = 0; self.act_bad = {}
        self.actO = None
    def _act(self, a, b):      # frame difference per 16x16 block
        d = self.np.abs(a.astype(self.np.int16) - b.astype(self.np.int16))
        return d.reshape(FH // 16, 16, FW // 16, 16).mean(axis=(1, 3))
    def feed(self, frame):
        np = self.np; k = len(self.P); self.P.append(frame)
        t = k / 5.0
        if any(a0 - 1.0 <= t <= b0 + 1.0 for a0, b0 in ORIG_UNUSABLE): self.bad = 0; self.act_bad = {}; return None
        lo, hi = max(0, k - 5), min(len(self.O), k + 6)
        if lo >= hi: return None
        errs = [float(np.abs(self.O[j].astype(np.int16) - frame.astype(np.int16)).mean()) for j in range(lo, hi)]
        e = min(errs)
        self.bad = self.bad + 1 if e > IMG_ERR else 0
        if self.bad >= IMG_N:
            return ('image', 'from %.1f s the picture differs from the original (mean grey error %.1f over %.0f s, best match within +-1 s)' % (t - IMG_N / 5.0, e, IMG_N / 5.0), t - IMG_N / 10.0)
        if k >= 10 and k % 5 == 0 and k >= self.start_k + 26:     # animation, once per second
            pa = sum(self._act(self.P[i], self.P[i - 1]) for i in range(k - 4, k + 1))
            best = None
            for sh in range(-2, 3):
                a0 = k - 4 + sh
                if a0 < 1 or a0 + 4 >= len(self.O): continue
                oa = sum(self._act(self.O[i], self.O[i - 1]) for i in range(a0, a0 + 5))
                best = oa if best is None else np.maximum(best, oa)
            if best is None: return None
            moving = (best > ACT_HI) & (pa < ACT_LO)
            moving[(FH - 28) // 16:, :] = False      # the subtitle band (y >= 672 of 768): text changes are events, not animation
            for (by, bx) in zip(*np.nonzero(moving)):
                self.act_bad[(by, bx)] = self.act_bad.get((by, bx), 0) + 1
            for key in list(self.act_bad):
                if not moving[key]: self.act_bad[key] = 0
            worst = [(v, key) for key, v in self.act_bad.items() if v >= ACT_N]
            if worst:
                v, (by, bx) = max(worst)
                return ('animation', 'at %.1f s the original animates the area x %d-%d, y %d-%d (of 1024x768) and the port does not (%d s in a row): a mouth, a hand, a sprite that does not move' % (t, bx * 64, bx * 64 + 63, by * 64, by * 64 + 63, v), t)
        return None

def report(div, rec, port_rows):
    kind, text, t = div
    out = ['# First divergence of the port from the original\n', 'Generated by `python -I tools/regress/watch.py`.\n', '**%s**: %s\n' % (kind, text)]
    import bisect
    ts = [r['t'] for r in rec]
    r = rec[min(bisect.bisect_left(ts, t), len(rec) - 1)]; p = min(port_rows, key=lambda q: abs(q['t'] - t))
    out.append('| | original | port |\n|---|---|---|')
    out.append('| room | %s | %s |' % (r['room'], p['room']))
    out.append('| hero | %s | %s |' % ((r.get('hero') or {}), p.get('hero')))
    out.append('| camera | %s | %s |' % (r.get('cam'), p.get('cam')))
    out.append('| inventory | %s | %s |' % (r.get('inv'), p.get('inv')))
    out.append('| pointer | %s,%s cursor %s | %s,%s cursor %s |' % (r.get('mx'), r.get('my'), r.get('cursor'), p.get('mx'), p.get('my'), p.get('cursor')))
    out.append('| busy / inventory screen open | - | %s / %s |' % (p.get('busy'), p.get('inv_open')))
    out.append('| subtitle | - | %s |' % p.get('sub'))
    open(ROOT + '/docs/DIVERGENCE.md', 'w').write('\n'.join(out) + '\n')
    print('\n'.join(out))
    return r, p

def picture(t):
    src = ROOT + '/recordings/chapitre1/screen.mp4'
    if not os.path.exists(src): src = ROOT + '/recordings/chapitre1/screen_small.mp4'
    try:
        from PIL import Image
        def fr(path, tt):
            d = subprocess.run(['ffmpeg', '-loglevel', 'error', '-ss', '%.2f' % tt, '-i', path, '-frames:v', '1', '-vf', 'scale=512:384', '-f', 'image2pipe', '-vcodec', 'png', '-'], capture_output=True).stdout
            return Image.open(io.BytesIO(d)).convert('RGB') if d else Image.new('RGB', (512, 384))
        os.makedirs(B + '/compare', exist_ok=True)
        im = Image.new('RGB', (1024, 384)); im.paste(fr(src, T0 + t), (0, 0)); im.paste(fr(B + '/run.mp4', t), (512, 0)); im.save(B + '/compare/divergence.png')
        print('picture (original left, port right): build/compare/divergence.png')
    except Exception as e:
        print('no picture:', e)

def main():
    rec = load_rec(); chk = Checker(rec)
    if '--frames' in sys.argv:       # offline: the frames file of a previous run
        import numpy as np
        path = sys.argv[sys.argv.index('--frames') + 1]; img = ImageChecker(); data = open(path, 'rb').read()
        for i in range(len(data) // (FW * FH)):
            d = img.feed(np.frombuffer(data[i * FW * FH:(i + 1) * FW * FH], dtype=np.uint8).reshape(FH, FW))
            if d: print(d[0], d[1]); return 1
        print('no divergence in %d frames' % (len(data) // (FW * FH))); return 0
    if '--log' in sys.argv:
        path = sys.argv[sys.argv.index('--log') + 1] if sys.argv.index('--log') + 1 < len(sys.argv) else B + '/run_state.jsonl'
        rows = []
        for l in open(path):
            try: j = json.loads(l)
            except ValueError: continue
            if 'gtf' in j:
                rows.append(j)
                d = chk.feed(j)
                if d: report(d, rec, rows); return 1
        print('no divergence in', len(rows), 'lines (up to %.0f s)' % (rows[-1]['t'] if rows else 0)); return 0
    make_timeline.main()
    log = B + '/run_state.jsonl'
    cmd = [B + '/runaway_sdl.exe', '--newgame', '--timeline', B + '/timeline.txt', '--statelog', log, '--capture', B + '/run.mp4', '--until', str(int((1495 - T0) * 1000))]
    ffwd = 0
    if '--from' in sys.argv:       # jump: the game runs its first seconds on the virtual clock (a few seconds), pictures are compared from there on
        ffwd = int(float(sys.argv[sys.argv.index('--from') + 1]) * 5) * 200; cmd += ['--ffwd', str(ffwd)]
    img = ImageChecker(ffwd // 200) if '--no-images' not in sys.argv else None
    cmd += ['--framelog', B + '/frames.raw']
    for old in (log, B + '/frames.raw'):      # a leftover of the previous run would be read as if it were this one
        try: os.remove(old)
        except OSError: pass
    proc = subprocess.Popen(cmd, cwd=B, stdout=open(B + '/watch.log', 'w'), stderr=subprocess.STDOUT)
    rows = []; pos = 0; div = None; fpos = 0
    while proc.poll() is None and not div:
        time.sleep(0.5)
        if img:
            try:
                with open(B + '/frames.raw', 'rb') as f:
                    f.seek(fpos); data = f.read()
                import numpy as np
                n = len(data) // (FW * FH)
                for i in range(n):
                    d = img.feed(np.frombuffer(data[i * FW * FH:(i + 1) * FW * FH], dtype=np.uint8).reshape(FH, FW))
                    if d: div = d; break
                fpos += n * FW * FH
            except OSError: pass
            if div: break
        try:
            with open(log, 'rb') as f:
                f.seek(pos); data = f.read()
        except OSError: continue
        end = data.rfind(b'\n')
        if end < 0: continue
        pos += end + 1
        for l in data[:end + 1].decode('latin1').split('\n'):
            try: j = json.loads(l)
            except ValueError: continue
            if 'gtf' in j:
                rows.append(j); div = chk.feed(j)
                if div: break
    if div:
        proc.terminate()
        try: proc.wait(10)
        except subprocess.TimeoutExpired: subprocess.run(['taskkill', '/F', '/IM', 'runaway_sdl.exe'], capture_output=True)
        time.sleep(3)
        report(div, rec, rows); picture(div[2]); return 1
    print('no divergence up to %.0f s' % (rows[-1]['t'] if rows else 0)); return 0

if __name__ == '__main__': sys.exit(main())
