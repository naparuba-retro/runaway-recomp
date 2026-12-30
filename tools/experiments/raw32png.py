"""32-bit BGRA surface dump (pitch 4096, 1024x600) -> png: python -I tools/experiments/raw32png.py in.raw out.png"""
import struct, zlib, sys
raw = open(sys.argv[1], 'rb').read(); w, h = 1024, 600; rows = []
for y in range(h):
    row = bytearray([0]); line = raw[y * 4096: y * 4096 + w * 4]
    for x in range(w): row += bytes((line[x * 4 + 2], line[x * 4 + 1], line[x * 4]))
    rows.append(bytes(row))
def ch(t, d): c = struct.pack('>I', len(d)) + t + d; return c + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
open(sys.argv[2], 'wb').write(b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + ch(b'IDAT', zlib.compress(b''.join(rows))) + ch(b'IEND', b''))
