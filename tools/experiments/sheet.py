"""Contact sheet of the game's own back-buffer dumps (build/bb_NNN.raw, written by the watcher of native_main.c every 5 s): python -I tools/experiments/sheet.py [first last] -> build/sheet.png"""
import os as _os; _REPO = _os.path.dirname(_os.path.dirname(_os.path.dirname(_os.path.abspath(__file__)))).replace(chr(92), '/')
import struct, sys, glob, os
from PIL import Image, ImageDraw
files = sorted(glob.glob((_REPO + '/build/bb_*.raw')))
lo = int(sys.argv[1]) if len(sys.argv) > 1 else 0; hi = int(sys.argv[2]) if len(sys.argv) > 2 else 999
sel = [f for f in files if lo <= int(os.path.basename(f)[3:6]) <= hi]
cw, ch, cols = 384, 288, 4; rows = (len(sel) + cols - 1) // cols
sheet = Image.new('RGB', (cw * cols, ch * rows), (40, 40, 40)); d = ImageDraw.Draw(sheet)
for k, f in enumerate(sel):
    raw = open(f, 'rb').read(); w, h, pitch, bpp = struct.unpack('<IIII', raw[:16]); px = raw[16:]
    if bpp == 32:
        im = Image.frombuffer('RGBA', (pitch // 4, h), px[:pitch * h], 'raw', 'BGRA', 0, 1).crop((0, 0, w, h)).convert('RGB')
    else:
        im = Image.frombuffer('RGB', (pitch // 2, h), px[:pitch * h], 'raw', 'BGR;16', 0, 1).crop((0, 0, w, h))
    im = im.resize((cw, ch)); sheet.paste(im, ((k % cols) * cw, (k // cols) * ch)); d.text(((k % cols) * cw + 4, (k // cols) * ch + 4), os.path.basename(f)[3:6] + 's', fill=(255, 255, 0))
sheet.save((_REPO + '/build/sheet.png')); print(len(sel), 'frames')
