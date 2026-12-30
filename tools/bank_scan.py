"""Guess the frame count of strip-sprite sections: frame 0's strips must end exactly where frame 1 starts. Prints candidates per section."""
import struct, sys
def strips_len(data, p, n):
    q = p
    for _ in range(n):
        if q + 5 > len(data): return None
        m = data[q + 4]; q += 5 + 2 * m
    return q - p
def guess(data):
    out = []
    for c in range(2, 400):
        if c * 14 + 5 > len(data): break
        o0, = struct.unpack('<I', data[0:4]); o1, = struct.unpack('<I', data[14:18]); n0, = struct.unpack('<H', data[12:14])
        if o0 != 0 or n0 == 0 or n0 > 5000: break
        L = strips_len(data, c * 14, n0)
        if L is not None and L == o1: out.append(c)
    return out
if __name__ == '__main__':
    tag = sys.argv[1]; d = open('C:/Games/Runaway - A Road Adventure/Resource/RESOURCE.%s' % tag, 'rb').read()
    sizes = struct.unpack('<40I', d[160:320]); base = 320
    for i, sz in enumerate(sizes):
        if not sz: break
        print(tag, 'section', i, 'size', sz, 'frame count candidates', guess(d[base:base + sz])[:5]); base += sz
