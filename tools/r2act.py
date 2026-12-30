"""Drive Runaway 2 by hotspot code instead of pixels (works on the native port and on the original exe).
  r2act.py look CODE         verb 1 on hotspot CODE of the current screen
  r2act.py act CODE          verb 2
  r2act.py use ITEM CODE     hold inventory item ITEM (1-based id) and click hotspot CODE
  r2act.py codes             list codes with names
  r2act.py state             verb, held item, code under cursor, scroll
The hotspot map is read from the process memory (see r2hot.py for the addresses); the game window must be in front.
The cursor is moved to a visible pixel of the code, the code under the cursor is checked (0x131b5aa), then the click is sent."""
import os as _os; _REPO = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))).replace(chr(92), '/')
import ctypes, struct, subprocess, sys, time
import numpy as np
k32 = ctypes.windll.kernel32
pid = int(open((_REPO + '/build/r2play/pid.txt')).read())
h = k32.OpenProcess(0x0038, False, pid)
CTL = ['python', '-I', (_REPO + '/tools/r2ctl.py')]

def rd(a, n):
    b = ctypes.create_string_buffer(n); m = ctypes.c_size_t()
    if not k32.ReadProcessMemory(h, ctypes.c_void_p(a), b, n, ctypes.byref(m)): raise SystemExit('read fail %x' % a)
    return b.raw
def wr(a, data):
    m = ctypes.c_size_t(); k32.WriteProcessMemory(h, ctypes.c_void_p(a), data, len(data), ctypes.byref(m))
u16 = lambda a: struct.unpack('<H', rd(a, 2))[0]
s16 = lambda a: struct.unpack('<h', rd(a, 2))[0]
u32 = lambda a: struct.unpack('<I', rd(a, 4))[0]
u8 = lambda a: rd(a, 1)[0]
def ctl(*a): return subprocess.run(CTL + [str(x) for x in a], capture_output=True, text=True).stdout

def screen():
    mp = u32(0x160ff64); stride = u16(0x12448b0); sx = s16(0xf3a764); sy = s16(0x12b3132)
    rows = max(700, sy + 700 - 0x54)          # the picture may be scrolled down: read as far as the window reaches
    b = ctypes.create_string_buffer(stride * rows); got = ctypes.c_size_t()
    while not k32.ReadProcessMemory(h, ctypes.c_void_p(mp), b, stride * rows, ctypes.byref(got)) and rows > 600: rows -= 4      # a low room has a shorter map
    m = np.frombuffer(b.raw[:stride * rows], dtype=np.uint8).reshape(rows, stride)
    i2c = np.frombuffer(rd(0x16116a0, 256), dtype=np.uint8)
    return m, i2c[m], sx, sy

def name(c): return rd(0x147a080 + c * 101, 101).split(b'\0')[0].decode('latin1')

def point(code):
    m, cm, sx, sy = screen()
    ys, xs = np.nonzero(cm == code)
    if len(xs) == 0: return None
    scr_x = xs - sx; scr_y = ys - sy + 0x54
    ok = (scr_x >= 4) & (scr_x < 1020) & (scr_y >= 90) & (scr_y < 670)
    if not ok.any(): return None
    px, py = scr_x[ok], scr_y[ok]
    cx, cy = np.median(px), np.median(py)
    i = np.argmin((px - cx) ** 2 + (py - cy) ** 2)      # the visible pixel of the code nearest its centre
    return int(px[i]), int(py[i])

def aim(code):
    for _ in range(8):
        p = point(code)
        if not p:                       # off screen: push the cursor to the edge so that the view scrolls there
            m, cm, sx, sy = screen(); ys, xs = np.nonzero(cm == code)
            if len(xs) == 0: return None
            ctl('move', 3 if xs.mean() < sx + 512 else 1020, 380); time.sleep(4); continue
        ctl('move', p[0], p[1]); time.sleep(1.6)
        if u8(0x131b5aa) == code: return p
    return None

def do(verb, code, item=0):
    if verb: wr(0x0fd8d48, bytes([verb]))
    wr(0x147e1e0, bytes([item]))
    p = aim(code)
    if not p: print('cannot reach code %d (%s)' % (code, name(code))); return False
    ctl('click', p[0], p[1]); print('clicked code %d (%s) at %s verb %d item %d' % (code, name(code), p, verb, item)); return True

def drop():
    """put the held item back: the verb byte holds the item's cursor number meanwhile, and leaving it
    there crashes the game (cursor frame past the sheet)"""
    wr(0xfd8d48, b'\1'); wr(0x147e1e0, b'\0')

if __name__ == '__main__':
    a = sys.argv[1:]
    if a[0] == 'look': do(1, int(a[1]))
    elif a[0] == 'act': do(2, int(a[1]))
    elif a[0] == 'go': do(4, int(a[1]))      # verb 4 = exit
    elif a[0] == 'use': do(2, int(a[2]), int(a[1]))
    elif a[0] == 'state': print('verb', u8(0xfd8d48), 'item', u8(0x147e1e0), 'code', u8(0x131b5aa), 'scroll', s16(0xf3a764), s16(0x12b3132), 'action', u16(0x12448d4))
    elif a[0] == 'codes':
        m, cm, sx, sy = screen()
        for c in np.unique(cm):
            if c: print(int(c), name(int(c)), point(int(c)))
