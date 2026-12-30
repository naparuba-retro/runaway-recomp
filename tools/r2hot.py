"""List the hotspots of the current Runaway 2 screen from the live process (port or original).
r2hot.py            -> table of codes: name, screen bbox/centre, look/act action numbers, handler addresses
r2hot.py --png F    -> also a PNG overlay of the id map
Addresses come from FUN_00435760 (click) and FUN_00420326 (caption) of the decompilation:
  map ptr 0x160ff64, stride 0x12448b0 (u16), scroll x 0xf3a764 (s16), scroll y 0x12b3132 (s16),
  id->code 0x16116a0, names 0x147a080 (101 bytes each, index = code), verb table 0x1571b20 (u16[code*6+verb]),
  handler table 0x1521460 (u32[action]); the viewport starts at screen y 0x54.
"""
import os as _os; _REPO = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))).replace(chr(92), '/')
import ctypes, struct, sys
k32 = ctypes.windll.kernel32
pid = int(open((_REPO + '/build/r2play/pid.txt')).read())
h = k32.OpenProcess(0x0010, False, pid)

def rd(a, n):
    b = ctypes.create_string_buffer(n); m = ctypes.c_size_t()
    if not k32.ReadProcessMemory(h, ctypes.c_void_p(a), b, n, ctypes.byref(m)): raise SystemExit('read fail %x' % a)
    return b.raw
u16 = lambda a: struct.unpack('<H', rd(a, 2))[0]
s16 = lambda a: struct.unpack('<h', rd(a, 2))[0]
u32 = lambda a: struct.unpack('<I', rd(a, 4))[0]

mp = u32(0x160ff64); stride = u16(0x12448b0); sx = s16(0xf3a764); sy = s16(0x12b3132)
print('map ptr %08x stride %d scroll %d,%d' % (mp, stride, sx, sy))
H = 1200
data = rd(mp, stride * 700) if stride else b''
i2c = rd(0x16116a0, 256); names = rd(0x147a080, 101 * 256); verbs = rd(0x1571b20, 6 * 2 * 256)
import collections
box = collections.defaultdict(lambda: [10**9, 10**9, -1, -1, 0])
rows = len(data) // stride if stride else 0
for y in range(0, rows, 2):
    row = data[y * stride:(y + 1) * stride]
    for x in range(0, stride, 2):
        c = i2c[row[x]]
        if c:
            b = box[c]; b[0] = min(b[0], x); b[1] = min(b[1], y); b[2] = max(b[2], x); b[3] = max(b[3], y); b[4] += 1
vis = lambda x, y: (x - sx, y - sy + 0x54)
for c in sorted(box):
    x0, y0, x1, y1, n = box[c]
    nm = names[c * 101:c * 101 + 101].split(b'\0')[0].decode('latin1')
    v = struct.unpack('<6H', verbs[c * 12:c * 12 + 12])
    hs = [u32(0x1521460 + 4 * a) if a < 1000 else 0 for a in v[1:3]]
    cx, cy = vis((x0 + x1) // 2, (y0 + y1) // 2)
    print('code %3d n=%6d map(%d,%d)-(%d,%d) screen centre (%d,%d) name=%r actions=%s handlers=%s' % (c, n * 4, x0, y0, x1, y1, cx, cy, nm, v, ['%08x' % q for q in hs]))
