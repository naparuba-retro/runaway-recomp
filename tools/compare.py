"""Compare one driven run with one or more runs of the original (tools/drive.py).
Usage: python -I tools/compare.py REF[,REF2...] NAME      (folder names under build/cmp)
The original is not reproducible run to run, so a value counts as different only if NO reference run had it within WINDOW seconds."""
import os as _os; _REPO = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))).replace(chr(92), '/')
import bisect, glob, json, os, sys
from PIL import Image, ImageChops, ImageDraw

ROOT = (_REPO + '/build/')
WINDOW, MINSPAN = 0.25, 0.3
refs, name = sys.argv[1].split(','), sys.argv[2]


def load(n):
    return [json.loads(l) for l in open(ROOT + 'cmp/%s/state.jsonl' % n)]


R = [load(n) for n in refs]
T = [[r['t'] for r in x] for x in R]
run = load(name)
# samples are lined up on the last press (a run held back by the game would otherwise look different from then on)
BY = []
for ref in R:
    d = {}
    for x in ref: d.setdefault(x.get('ev'), []).append(x)
    BY.append(d)


def near_samples(r):
    out = []
    for ref, ts, by in zip(R, T, BY):
        if 'ev' not in r or None in by:
            out += ref[bisect.bisect_left(ts, r['t'] - WINDOW):bisect.bisect_right(ts, r['t'] + WINDOW)]
            continue
        same = by.get(r['ev'], [])
        hit = [x for x in same if abs(x['dt'] - r['dt']) <= WINDOW]
        out += hit or ([same[-1]] if same and r['dt'] > same[-1]['dt'] else [])
    return out

# story-flag bytes that change all the time (animation counters) are set aside
flags = [bytes.fromhex(r['flags']) for r in R[0]]
noisy = {i for i in range(len(flags[0])) if sum(a[i] != b[i] for a, b in zip(flags, flags[1:])) > len(flags) * 0.005}


def value(r, k):
    if k == 'hero': return (r['x'], r['y'])
    if k == 'camera': return tuple(r['cam'])
    if k == 'flags': return bytes(b for i, b in enumerate(bytes.fromhex(r['flags'])) if i not in noisy)
    return tuple(r[k]) if isinstance(r[k], list) else r[k]


def show(v, k, other):
    if k != 'flags': return str(v)
    idx = [i for i in range(256) if i not in noisy]
    return ' '.join('[%02x]=%d' % (idx[j], v[j]) for j in range(len(v)) if v[j] != other[j])[:80]


end = run[-1]['t'] if 'ev' in run[-1] else min([run[-1]['t']] + [t[-1] for t in T])
print('%s against %s, %.1f s compared' % (name, '+'.join(refs), end))
for k in ('room', 'hero', 'camera', 'cursor', 'held', 'inv', 'flags'):
    spans, start, last = [], None, None
    for r in run:
        if r['t'] > end: break
        v = value(r, k)
        near = [value(x, k) for x in near_samples(r)]
        if near and v not in near:
            if start is None: start = (r['t'], v, near[len(near) // 2])
            last = r['t']
        else:
            if start and last - start[0] > MINSPAN: spans.append(start + (last,))
            start = None
    if start and last - start[0] > MINSPAN: spans.append(start + (last,))
    if not spans: print('  %-7s same' % k); continue
    t, v, o, t2 = spans[0]
    print('  %-7s DIFFERS %.1f s in %d span(s); first %.1f-%.1f s: run %s | original %s' %
          (k, sum(s[3] - s[0] for s in spans), len(spans), t, t2, show(v, k, o), show(o, k, v)))

# screenshots: share of clearly different pixels against the closest reference
rows = []
for path in sorted(glob.glob(ROOT + 'cmp/%s/shot_*.png' % name)):
    f = os.path.basename(path)
    a = Image.open(path).convert('RGB')
    best = None
    for n in refs:
        q = ROOT + 'cmp/%s/%s' % (n, f)
        if not os.path.exists(q): continue
        b = Image.open(q).convert('RGB')
        if b.size != a.size: b = b.resize(a.size)
        mask = ImageChops.difference(a, b).convert('L').point(lambda p: 255 if p > 24 else 0)
        share = mask.histogram()[255] / (a.width * a.height)
        if best is None or share < best[0]: best = (share, b, mask)
    if best: rows.append((f, a, best))
if rows:
    w, h = 400, 300
    sheet = Image.new('RGB', (3 * w, h * len(rows)))
    for i, (f, a, (share, b, mask)) in enumerate(rows):
        for j, im in enumerate((b, a, mask.convert('RGB'))): sheet.paste(im.resize((w, h)), (j * w, i * h))
        ImageDraw.Draw(sheet).text((5, i * h + 5), '%s  %.1f%% differ   (original | run | difference)' % (f, share * 100), fill=(255, 255, 0))
    sheet.save(ROOT + 'cmp/sheet_%s.png' % name)
    print('  screens ' + ', '.join('%s %.1f%%' % (f[5:8], r[0] * 100) for f, a, r in rows))
