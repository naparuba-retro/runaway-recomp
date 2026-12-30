"""Compare the frames of a native replay (back-buffer dumps build/bb_NNN.raw taken by 'p' events: NNN = seconds since the replay start)
with the video of the original: python -I tools/replay_frames.py T0 [RECORDING] [first last]
For each dump the original frame is searched in T0+NNN +-0.4 s (nearest in time wins); prints the mean absolute difference (0..255) and the share of pixels
that differ by more than 40 (the game's own cursor and sub-pixel noise stay below)."""
import struct, sys, glob, os, subprocess, io
from PIL import Image
import numpy as np
t0 = float(sys.argv[1]); rec = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].isdigit() else 'chapitre1'
rest = [x for x in sys.argv[2:] if x.isdigit()]; lo = int(rest[0]) if rest else 0; hi = int(rest[1]) if len(rest) > 1 else 999
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
vid = os.path.join(root, 'recordings', rec, 'screen_small.mp4')
def ours(f):
    raw = open(f, 'rb').read(); w, h, pitch, bpp = struct.unpack('<IIII', raw[:16]); px = raw[16:]
    im = Image.frombuffer('RGBA', (pitch // 4, h), px[:pitch * h], 'raw', 'BGRA', 0, 1).crop((0, 0, w, h)).convert('RGB') if bpp == 32 else Image.frombuffer('RGB', (pitch // 2, h), px[:pitch * h], 'raw', 'BGR;16', 0, 1).crop((0, 0, w, h))
    return im.resize((256, 192))
def frame(t):
    out = subprocess.run(['ffmpeg', '-v', 'error', '-ss', '%.3f' % t, '-i', vid, '-frames:v', '1', '-f', 'image2pipe', '-vcodec', 'png', '-'], capture_output=True).stdout
    return Image.open(io.BytesIO(out)).convert('RGB').resize((256, 192))
tot = []
for f in sorted(glob.glob(os.path.join(root, 'build', 'bb_*.raw'))):
    n = int(os.path.basename(f)[3:6])
    if not lo <= n <= hi: continue
    a = np.asarray(ours(f), dtype=np.int16); best = None
    for k in range(-10, 11, 2):
        b = np.asarray(frame(t0 + n + k * 0.04), dtype=np.int16); d = np.abs(a - b).mean(axis=2)
        r = (d.mean(), (d > 40).mean(), k * 0.04)
        if best is None or r[0] < best[0]: best = r
    tot.append(best); print('%3d s  mean diff %5.2f  differing pixels %5.2f%%  (best shift %+.2f s)' % (n, best[0], best[1] * 100, best[2]))
if tot: print('average mean diff %.2f, worst %.2f' % (sum(x[0] for x in tot) / len(tot), max(x[0] for x in tot)))
