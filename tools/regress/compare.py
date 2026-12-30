"""Compare a run of the port (build/run_state.jsonl, build/run.mp4) with the recording of the original game (recordings/chapitre1).
Usage: python -I tools/regress/compare.py [seconds]  -> writes docs/COMPARISON.md and build/compare/*.png
Everything is aligned on T0 = the start of the narration (room 2010): port time t == recording time t + T0."""
import gzip, io, json, os, subprocess, sys
import numpy as np
from PIL import Image
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace(chr(92), '/')
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_timeline import T0
B = ROOT + '/build'; OUT = B + '/compare'; os.makedirs(OUT, exist_ok=True)
REC = ROOT + '/recordings/chapitre1'
SRC = REC + '/screen.mp4' if os.path.exists(REC + '/screen.mp4') else REC + '/screen_small.mp4'

def cursor_class(c):
    c = c or 0
    if c == 0: return 'none'
    if c < 4: return 'verb%d' % c
    if c < 8: return 'exit'
    return 'item' if c >= 39 else 'other'

def load():
    rec = [json.loads(l) for l in gzip.open(REC + '/state.jsonl.gz', 'rt')]
    rec = [dict(r, t=r['t'] - T0) for r in rec if r['t'] >= T0 and 'room' in r]
    port, ev = [], []
    for l in open(B + '/run_state.jsonl'):
        try: j = json.loads(l)
        except ValueError: continue
        (ev if 'ev' in j else port).append(j)
    return rec, port, ev

def at(rows, ts, t):
    i = int(np.searchsorted(ts, t)); return rows[min(i, len(rows) - 1)]

def video(path, start, n, fps=5, w=128, h=96):
    cmd = ['ffmpeg', '-loglevel', 'error', '-ss', str(start), '-i', path, '-vf', 'fps=%d,scale=%d:%d,format=gray' % (fps, w, h), '-frames:v', str(n), '-f', 'rawvideo', '-']
    raw = subprocess.run(cmd, capture_output=True).stdout
    return np.frombuffer(raw[:len(raw) // (w * h) * w * h], dtype=np.uint8).reshape(-1, h, w).astype(np.float32)

def frame_png(path, t, scale=(512, 384)):
    p = subprocess.run(['ffmpeg', '-loglevel', 'error', '-ss', '%.2f' % t, '-i', path, '-frames:v', '1', '-vf', 'scale=%d:%d' % scale, '-f', 'image2pipe', '-vcodec', 'png', '-'], capture_output=True).stdout
    return Image.open(io.BytesIO(p)).convert('RGB') if p else Image.new('RGB', scale)


def cursor_templates(wanted):
    """The pointer pictures of chapter 1 (Resource.000 entry 112, 904x540 RGB565, key 0x6841, 15 x 60 px cells): {idx: (rgb 60x60, mask 60x60)}."""
    import struct
    f = open('C:/Games/Runaway - A Road Adventure/Resource/Resource.000', 'rb'); f.seek(0x14)
    offs = struct.unpack('<500I', f.read(2000)); sizes = struct.unpack('<500I', f.read(2000))
    f.seek(offs[112]); a = np.frombuffer(f.read(904 * 540 * 2), dtype='<u2').reshape(540, 904)
    rgb = np.dstack([((a >> 11) & 31) << 3, ((a >> 5) & 63) << 2, (a & 31) << 3]).astype(np.int16); mask = a != 0x6841
    out = {}
    for i in wanted:
        r, c = divmod(i, 15)
        if r < 9: out[i] = (rgb[r * 60:r * 60 + 60, c * 60:c * 60 + 60], mask[r * 60:r * 60 + 60, c * 60:c * 60 + 60])
    return out

def full_frames(path, start, count, fps=1):
    """Full size RGB frames, streamed (1024x768)."""
    cmd = ['ffmpeg', '-loglevel', 'error', '-ss', str(start), '-i', path, '-vf', 'fps=%d' % fps, '-frames:v', str(count), '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-']
    p = subprocess.Popen(cmd, stdout=subprocess.PIPE); size = 1024 * 768 * 3
    while True:
        b = p.stdout.read(size)
        if len(b) < size: break
        yield np.frombuffer(b, dtype=np.uint8).reshape(768, 1024, 3).astype(np.int16)
    p.stdout.close(); p.wait()

def pointer_drawn(frame, x, y, tpls):
    """Best match of the pointer pictures around (x, y), searched +-8 px (the hot spot of the picture is not known exactly)."""
    best = 0.0
    for idx, (rgb, mask) in tpls.items():
        n = int(mask.sum())
        if n < 20: continue
        for dy in range(-8, 9, 4):
            for dx in range(-8, 9, 4):
                x0, y0 = x - 30 + dx, y - 30 + dy
                if x0 < 0 or y0 < 0 or x0 + 60 > 1024 or y0 + 60 > 768: continue
                d = np.abs(frame[y0:y0 + 60, x0:x0 + 60] - rgb).max(axis=2)
                sc = float(((d < 48) & mask).sum()) / n
                if sc > best: best = sc
    return best

def intervals(path, start, n, fps=5):
    """Intervals (s) where a subtitle is on screen: bright pixels in the band under the picture."""
    cmd = ['ffmpeg', '-loglevel', 'error', '-ss', str(start), '-i', path, '-vf', 'fps=%d,crop=1024:60:0:690,format=gray' % fps, '-frames:v', str(n), '-f', 'rawvideo', '-']
    raw = subprocess.run(cmd, capture_output=True).stdout
    v = np.frombuffer(raw[:len(raw) // (1024 * 60) * 1024 * 60], dtype=np.uint8).reshape(-1, 60, 1024)
    on = (v > 150).sum(axis=(1, 2)) > 40; out = []; s0 = None
    for i, x in enumerate(on):
        if x and s0 is None: s0 = i
        if not x and s0 is not None:
            if i - s0 >= 3: out.append((s0 / fps, i / fps))
            s0 = None
    return out

def pct(x, tot): return '%.1f %%' % (100.0 * x / tot) if tot else 'n/a'

def main():
    secs = float(sys.argv[1]) if len(sys.argv) > 1 else None
    rec, port, ev = load()
    end = min(rec[-1]['t'], port[-1]['t']) if port else 0
    if secs: end = min(end, secs)
    rts = np.array([r['t'] for r in rec]); pts = np.array([r['t'] for r in port])
    L = []; add = L.append

    def first_rooms(rows):
        d = {}
        for r in rows:
            if r['t'] > end: break
            d.setdefault(r['room'], r['t'])
        return d
    fr, fp = first_rooms(rec), first_rooms(port)

    secs_n = int(end); rows = []
    for s in range(secs_n):
        a, b = at(rec, rts, s + .5), at(port, pts, s + .5)
        ha, hb = a.get('hero') or {}, b.get('hero') or {}
        both = ha.get('scale', 0) > 0 and hb.get('scale', 0) > 0
        diff = 0
        fa, fb = a.get('flags', ''), b.get('flags', '')
        for i in range(0x20, min(len(fa), len(fb)) // 2):
            if fa[2 * i:2 * i + 2] != fb[2 * i:2 * i + 2]: diff += 1
        rows.append(dict(s=s, room=a['room'] == b['room'], both=both,
                         pos=(abs(ha['x'] - hb['x']) + abs(ha['y'] - hb['y'])) if both else None,
                         head=(ha['heading'] == hb['heading']) if both else None,
                         cur=cursor_class(a.get('cursor')) == cursor_class(b.get('cursor')),
                         inv=sorted(a.get('inv') or []) == sorted(b.get('inv') or []), flags=diff))

    nfr = int(end * 5)
    va = video(SRC, T0, nfr); vb = video(B + '/run.mp4', 0, nfr)
    n = min(len(va), len(vb)); mae = np.abs(va[:n] - vb[:n]).mean(axis=(1, 2))

    # ---- pointer drawn (looked for in the picture itself)
    wanted = sorted({min(int(r.get('cursor') or 0), 134) for r in rec + port} | set(range(0, 9)))
    tpls = cursor_templates(wanted)
    ptr = []
    fa_it = full_frames(SRC, T0 + 0.5, secs_n); fb_it = full_frames(B + '/run.mp4', 0.5, secs_n)
    for sidx in range(secs_n):
        fa = next(fa_it, None); fb = next(fb_it, None)
        if fa is None or fb is None: break
        r = at(rec, rts, sidx + .5); mx, my = r['mx'], r['my']
        ptr.append((sidx, pointer_drawn(fa, mx, my, tpls) > 0.6, pointer_drawn(fb, mx, my, tpls) > 0.6))
    # ---- subtitles
    sa = intervals(SRC, T0, int(end * 5)); sb = intervals(B + '/run.mp4', 0, int(end * 5))
    # ---- flags of the first frame
    fa0, fb0 = rec[0].get('flags', ''), port[0].get('flags', '')
    flag_diff = [(0x9d4400 + i, int(fa0[2 * i:2 * i + 2], 16), int(fb0[2 * i:2 * i + 2], 16)) for i in range(min(len(fa0), len(fb0)) // 2) if fa0[2 * i:2 * i + 2] != fb0[2 * i:2 * i + 2]]
    add('# Comparison of the port with the original (chapter 1, from the new game)\n')
    add('Generated by `python -I tools/regress/compare.py`; the run by `python -I tools/regress/run.py` (real time, recorded pointer injected, state logged, screen recorded).')
    add('Window compared: %d s of game time (recording t = %.1f s to %.1f s).\n' % (end, T0, T0 + end))
    add('## Summary\n')
    add('| metric | value |\n|---|---|')
    add('| screen: frames within 6/255 mean error | %s (%d frames at 5 fps) |' % (pct(int((mae < 6).sum()), n), n))
    add('| screen: frames within 15/255 | %s |' % pct(int((mae < 15).sum()), n))
    add('| same room (per second) | %s |' % pct(sum(r['room'] for r in rows), len(rows)))
    hb = [r for r in rows if r['both']]
    add('| hero position within 30 px (seconds with the hero on screen in both) | %s of %d s |' % (pct(sum(1 for r in hb if r['pos'] is not None and r['pos'] <= 30), len(hb)), len(hb)))
    add('| hero heading identical | %s |' % pct(sum(1 for r in hb if r['head']), len(hb)))
    add('| pointer picture (class) identical | %s |' % pct(sum(r['cur'] for r in rows), len(rows)))
    add('| inventory identical | %s |' % pct(sum(r['inv'] for r in rows), len(rows)))
    add('| story flags (0x9d4420-ff) all identical | %s |' % pct(sum(1 for r in rows if r['flags'] == 0), len(rows)))
    add('| pointer drawn in both | %s |' % pct(sum(1 for _, x, y in ptr if x and y), len(ptr)))
    add('| pointer drawn only in the port | %s |' % pct(sum(1 for _, x, y in ptr if y and not x), len(ptr)))
    add('| pointer drawn only in the original | %s |' % pct(sum(1 for _, x, y in ptr if x and not y), len(ptr)))
    add('| pointer absent in both | %s |' % pct(sum(1 for _, x, y in ptr if not x and not y), len(ptr)))
    add('')
    add('## Rooms: first entry (seconds after the start of the game)\n')
    add('| room | original | port | delta |\n|---|---|---|---|')
    for k in sorted(set(fr) | set(fp), key=lambda k: fr.get(k, 1e9)):
        a, b = fr.get(k), fp.get(k)
        add('| %s | %s | %s | %s |' % (k, '%.1f' % a if a is not None else '-', '%.1f' % b if b is not None else '-', '%+.1f' % (b - a) if a is not None and b is not None else ''))
    add('\n## Per minute\n')
    add('| minute | screen < 6 | screen < 15 | room | hero pos | heading | pointer | inventory |\n|---|---|---|---|---|---|---|---|')
    for m in range(0, int(end // 60) + 1):
        s0, s1 = m * 60, min((m + 1) * 60, secs_n)
        rr = rows[s0:s1]; mm = mae[s0 * 5:min(s1 * 5, n)]
        if not rr or not len(mm): continue
        hbm = [r for r in rr if r['both']]
        add('| %d | %s | %s | %s | %s | %s | %s | %s |' % (m, pct(int((mm < 6).sum()), len(mm)), pct(int((mm < 15).sum()), len(mm)), pct(sum(r['room'] for r in rr), len(rr)),
            pct(sum(1 for r in hbm if r['pos'] is not None and r['pos'] <= 30), len(hbm)) if hbm else '-', pct(sum(1 for r in hbm if r['head']), len(hbm)) if hbm else '-',
            pct(sum(r['cur'] for r in rr), len(rr)), pct(sum(r['inv'] for r in rr), len(rr))))

    add('\n## Largest screen differences (30 s windows)\n')
    wins = sorted(range(0, max(n - 150, 1), 50), key=lambda i: -float(mae[i:i + 150].mean()))
    picked = []
    for i in wins:
        if all(abs(i - j) > 150 for j in picked): picked.append(i)
        if len(picked) >= 6: break
    for i in sorted(picked):
        t = i / 5.0 + 15
        im = Image.new('RGB', (1024, 384)); im.paste(frame_png(SRC, T0 + t), (0, 0)); im.paste(frame_png(B + '/run.mp4', t), (512, 0))
        name = 'diff_%04ds.png' % int(t); im.save(OUT + '/' + name)
        add('- t = %d s (mean error %.1f/255 over the window): original left, port right: `build/compare/%s`' % (t, float(mae[i:i + 150].mean()), name))

    add('\n## Pointer drawn only in the port (seconds after the start, first 40)\n')
    only = [s_ for s_, x, y in ptr if y and not x]
    add((', '.join(str(v) for v in only[:40]) + (' ...' if len(only) > 40 else '')) if only else 'none')
    add('\n## Subtitles: when each line is on screen (seconds after the start)\n')
    add('Original: %d intervals, port: %d. Lines are paired in order; once the two runs have diverged the pairing is only indicative.\n' % (len(sa), len(sb)))
    add('| # | original | port | start delta | length delta |\n|---|---|---|---|---|')
    for k in range(min(len(sa), len(sb), 40)):
        add('| %d | %.1f - %.1f | %.1f - %.1f | %+.1f | %+.1f |' % (k, sa[k][0], sa[k][1], sb[k][0], sb[k][1], sb[k][0] - sa[k][0], (sb[k][1] - sb[k][0]) - (sa[k][1] - sa[k][0])))
    if sa and sb:
        m = min(len(sa), len(sb)); d = sorted(abs(sb[k][0] - sa[k][0]) for k in range(m)); add('\nMedian absolute start difference over %d pairs: %.1f s.' % (m, d[m // 2]))
    add('\n## Story flags that differ in the first frame\n')
    add('| address | original | port |\n|---|---|---|')
    for ad, va_, vb_ in flag_diff[:60]: add('| 0x%x | %d | %d |' % (ad, va_, vb_))
    if len(flag_diff) > 60: add('| ... | %d more | |' % (len(flag_diff) - 60))
    add('\n## Sound\n')
    names = {}
    for e in ev: names[e['ev']] = names.get(e['ev'], 0) + 1
    add('The recording has no audio track, so sound cannot be compared with it. What the port played is logged (`ev` lines of build/run_state.jsonl): %s.' % ', '.join('%d %s' % (v, k) for k, v in sorted(names.items())))
    add('Voices are the game\'s own clips triggered by its own script calls; their timing is checked indirectly through the subtitles on screen.')
    open(ROOT + '/docs/COMPARISON.md', 'w').write('\n'.join(L) + '\n')
    print('\n'.join(L[:24]))

if __name__ == '__main__': main()
