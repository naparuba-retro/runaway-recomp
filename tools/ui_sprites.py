"""Decode the strip-sprite banks of a resource archive (RESOURCE.A00/A02/...) into PNGs with alpha.
Usage: python -I tools/ui_sprites.py A02 [section count-per-section ...]   (counts: sprite entries per section, from the game loader)
A section is a table of 14-byte entries (u32 data offset, u16 x, u16 w, u16 y, u16 y2, u16 strip count) followed by the strips:
{u16 x, u16 y, u8 n, n * u16 rgb565}."""
import struct, sys, os
import numpy as np
from PIL import Image
GAME = 'C:/Games/Runaway - A Road Adventure'
tag = sys.argv[1]; counts = [int(x, 0) for x in sys.argv[2:]]
d = open('%s/Resource/RESOURCE.%s' % (GAME, tag), 'rb').read()
offs = struct.unpack('<%dI' % 40, d[:160]); sizes = struct.unpack('<40I', d[160:320])
out = '%s/extracted/ui' % GAME; os.makedirs(out, exist_ok=True)
base = 320
for sec, cnt in enumerate(counts):
    sz = sizes[sec]; data = d[base:base + sz]; base += sz
    for i in range(cnt):
        off, = struct.unpack('<I', data[i * 14:i * 14 + 4]); n, = struct.unpack('<H', data[i * 14 + 12:i * 14 + 14])
        p = off + cnt * 14; strips = []; x0 = y0 = 1 << 30; x1 = y1 = 0
        for _ in range(n):
            x, y, m = struct.unpack('<HHB', data[p:p + 5]); p += 5
            px = np.frombuffer(data[p:p + m * 2], dtype='<u2'); p += m * 2
            strips.append((x, y, px)); x0 = min(x0, x); y0 = min(y0, y); x1 = max(x1, x + m); y1 = max(y1, y + 1)
        if not strips: continue
        W, H = x1 - x0, y1 - y0
        a = np.zeros((H, W, 4), dtype=np.uint8)
        for x, y, px in strips:
            r = ((px >> 11) & 31) << 3; g = ((px >> 5) & 63) << 2; b = (px & 31) << 3
            a[y - y0, x - x0:x - x0 + len(px)] = np.stack([r, g, b, np.full(len(px), 255)], axis=1)
        Image.fromarray(a, 'RGBA').save('%s/%s_s%d_%03d_x%d_y%d.png' % (out, tag, sec, i, x0, y0))
    print('section', sec, cnt, 'frames')
