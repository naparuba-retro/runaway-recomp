"""Sweep the real cursor over the Runaway 2 scene and list the hotspots: one tile per distinct caption (the caption band is compared by pixels),
with the number of grid points and their bounding box.  usage: r2scan.py NAME [STEP]  -> build/r2play/NAME.png and NAME.txt"""
import os as _os; _REPO = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))).replace(chr(92), '/')
import ctypes, hashlib, sys, time
from PIL import Image, ImageGrab
u32 = ctypes.windll.user32; u32.SetProcessDPIAware()
name = sys.argv[1]; step = int(sys.argv[2]) if len(sys.argv) > 2 else 32
OUT = (_REPO + '/build/r2play/')
groups = {}
def band():
    return ImageGrab.grab((300, 686, 724, 716))
u32.SetCursorPos(512, 30); time.sleep(0.4)
import os
x0, y0, x1, y1 = [int(v) for v in os.environ.get('R2REGION', '16,100,1010,680').split(',')]
for y in range(y0, y1, step):
    for x in range(x0, x1, step):
        u32.SetCursorPos(x, y); time.sleep(0.22)
        b = band()
        key = hashlib.md5(b.tobytes()).hexdigest()
        g = groups.setdefault(key, {'img': b, 'pts': []}); g['pts'].append((x, y))
tiles = []
with open(OUT + name + '.txt', 'w') as f:
    for i, (k, g) in enumerate(sorted(groups.items(), key=lambda kv: len(kv[1]['pts']))):
        xs = [p[0] for p in g['pts']]; ys = [p[1] for p in g['pts']]
        f.write('%d n=%d bbox=%d,%d-%d,%d first=%s\n' % (i, len(g['pts']), min(xs), min(ys), max(xs), max(ys), g['pts'][0]))
        t = Image.new('RGB', (424, 62)); t.paste(g['img'], (0, 0)); tiles.append((i, t))
s = Image.new('RGB', (424 * 2, 36 * ((len(tiles) + 1) // 2 + 1)))
for i, t in tiles: s.paste(t.crop((0, 0, 424, 36)), ((i % 2) * 424, (i // 2) * 36))
s.save(OUT + name + '.png'); print(len(groups), 'distinct captions')
