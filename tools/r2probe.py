"""Hover a list of points in the Runaway 2 window and make one contact sheet: each tile is the area around the cursor plus the caption line.  usage: r2probe.py NAME x,y x,y ..."""
import os as _os; _REPO = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))).replace(chr(92), '/')
import subprocess, sys, time
from PIL import Image
name = sys.argv[1]; pts = [tuple(int(v) for v in p.split(',')) for p in sys.argv[2:]]
tiles = []
for i, (x, y) in enumerate(pts):
    subprocess.run(['python', '-I', (_REPO + '/tools/r2ctl.py'), 'move', str(x), str(y)], capture_output=True); time.sleep(0.9)
    subprocess.run(['python', '-I', (_REPO + '/tools/r2ctl.py'), 'shot', '_p'], capture_output=True)
    im = Image.open((_REPO + '/build/r2play/_p.png')).convert('RGB')
    t = Image.new('RGB', (320, 260)); t.paste(im.crop((max(0, x - 160), max(0, y - 100), max(0, x - 160) + 320, max(0, y - 100) + 200)), (0, 0)); t.paste(im.crop((352, 686, 672, 746)).resize((320, 60)), (0, 200)); tiles.append(t)
cols = min(4, len(tiles)); rows = (len(tiles) + cols - 1) // cols
s = Image.new('RGB', (320 * cols, 260 * rows))
for k, t in enumerate(tiles): s.paste(t, ((k % cols) * 320, (k // cols) * 260))
s.save((_REPO + '/build/r2play/%s.png') % name)
