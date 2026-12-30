"""game back-buffer dump (header w,h,pitch,bpp + pixels) -> png: python -I tools/experiments/bb2png.py in.raw out.png"""
import struct, zlib, sys
raw = open(sys.argv[1], 'rb').read(); w, h, pitch, bpp = struct.unpack('<IIII', raw[:16]); px = raw[16:]; rows = []
for y in range(h):
    row = bytearray([0]); line = px[y * pitch:(y + 1) * pitch]
    for x in range(w):
        if bpp == 32: row += bytes((line[x * 4 + 2], line[x * 4 + 1], line[x * 4]))
        else:
            v = line[x * 2] | line[x * 2 + 1] << 8; row += bytes(((v >> 11) * 255 // 31, ((v >> 5) & 63) * 255 // 63, (v & 31) * 255 // 31))
    rows.append(bytes(row))
def ch(t, d): c = struct.pack('>I', len(d)) + t + d; return c + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
open(sys.argv[2], 'wb').write(b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + ch(b'IDAT', zlib.compress(b''.join(rows))) + ch(b'IEND', b''))
