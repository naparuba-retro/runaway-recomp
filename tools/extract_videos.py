"""Rebuild playable Bink files from Datav/: the first 1024 bytes of every DATAVxxx.nnn are replaced; the real headers are in
DATAVC00.000 (index: u32 data_offset = XOR key low byte, u32 count, count x 15-byte names, count x 2048-byte records whose first
1024 bytes, chain-XOR decoded, are the header). Usage: python tools/extract_videos.py OUTDIR"""
import os, sys, struct
GAME = 'C:/Games/Runaway - A Road Adventure'
out = sys.argv[1] if len(sys.argv) > 1 else GAME + '/extracted/video'
os.makedirs(out, exist_ok=True)
d = open(GAME + '/Datav/DATAVC00.000', 'rb').read()
doff, count = struct.unpack('<II', d[:8]); key = doff & 0xff
def dec(b):
    o = bytearray(); prev = key
    for c in b: o.append(c ^ prev); prev = c
    return bytes(o)
names = [dec(d[8 + i * 15: 8 + (i + 1) * 15]).split(b'\0')[0].decode('latin1') for i in range(count)]
base = 8 + count * 15
n = 0
for i, nm in enumerate(names):
    rec = d[base + i * 2048: base + (i + 1) * 2048]
    hdr = dec(rec[:1024])
    src = GAME + '/Datav/' + nm
    if not os.path.exists(src): print('missing', nm); continue
    data = open(src, 'rb').read()
    open(os.path.join(out, nm.replace('.', '_') + '.bik'), 'wb').write(hdr + data[1024:]); n += 1
print(n, 'videos written to', out)
