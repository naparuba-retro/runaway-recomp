"""RGB565 1024x600 raw -> png: python -I tools/experiments/raw2png.py in.raw out.png"""
import struct, zlib, sys
raw = open(sys.argv[1], 'rb').read(); w, h = 1024, 600; rows = []
for y in range(h):
    row = bytearray([0])
    for x in range(w):
        v = struct.unpack_from('<H', raw, (y * w + x) * 2)[0]
        row += bytes(((v >> 11) * 255 // 31, ((v >> 5) & 63) * 255 // 63, (v & 31) * 255 // 31))
    rows.append(bytes(row))
def ch(t, d): c = struct.pack('>I', len(d)) + t + d; return c + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
open(sys.argv[2], 'wb').write(b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + ch(b'IDAT', zlib.compress(b''.join(rows))) + ch(b'IEND', b''))
