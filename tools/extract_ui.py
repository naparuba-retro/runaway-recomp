"""Extract the interface graphics from RESOURCE.000 (the game's master resource: a 0x14-byte settings prefix, then 500 u32 offsets and
500 u32 sizes; see FUN_0040e050). Writes PNGs into <game>/extracted/ui:
  R000_131_inventory_bg.png      1024x600 inventory screen (logo, portrait oval)     (FUN_0040d300)
  R000_133_inventory_panel.png   768x576 brown panel drawn at (12,12)                 (FUN_0040ffe0)
  R000_132_options_bg.png        options screen
  R000_112..117_sheet_chN.png    904x540 cursor + object-icon sheets per chapter, colour key 0x6841 (FUN_00405730 ...)
  R000_119..124_icons_chN/NN.png chapter item icons, 80x80 each (0x3200 bytes), indexed by DAT_009dcd00[item id]
  R000_<n>_full.png              other full-screen pictures (crucifix, map...)
Entries 125/126 and 148/149 are the fonts (glyph data + width table), loaded by FUN_0040e050."""
import struct, os, sys
import numpy as np
from PIL import Image
GAME = 'C:/Games/Runaway - A Road Adventure'
f = open(GAME + '/Resource/Resource.000', 'rb'); f.seek(0x14)
offs = struct.unpack('<500I', f.read(2000)); sizes = struct.unpack('<500I', f.read(2000))
out = GAME + '/extracted/ui/'; os.makedirs(out, exist_ok=True)
def blob(i): f.seek(offs[i]); return f.read(sizes[i])
def img(d, w, h, key=None):
    a = np.frombuffer(d[:w * h * 2], dtype='<u2').reshape(h, w)
    rgb = np.dstack([((a >> 11) & 31) << 3, ((a >> 5) & 63) << 2, (a & 31) << 3]).astype('uint8')
    if key is None: return Image.fromarray(rgb)
    alpha = np.where(a == key, 0, 255).astype('uint8')
    return Image.fromarray(np.dstack([rgb, alpha]), 'RGBA')
img(blob(131), 1024, 600).save(out + 'R000_131_inventory_bg.png')
img(blob(133), 768, 576).save(out + 'R000_133_inventory_panel.png')
img(blob(132), 1024, 600).save(out + 'R000_132_options_bg.png')
for k, i in enumerate(range(112, 118)): img(blob(i), 904, sizes[i] // 2 // 904, key=0x6841).save(out + 'R000_%d_sheet_ch%d.png' % (i, k + 1))
for k, i in enumerate(range(119, 125)):
    d = blob(i); os.makedirs(out + 'icons_ch%d' % (k + 1), exist_ok=True)
    for n in range(sizes[i] // 0x3200): img(d[n * 0x3200:(n + 1) * 0x3200], 80, 80).save(out + 'icons_ch%d/%02d.png' % (k + 1, n + 1))
for i in range(500):
    if sizes[i] == 1228800 and i not in (131, 132): img(blob(i), 1024, 600).save(out + 'R000_%d_full.png' % i)
print('done')
