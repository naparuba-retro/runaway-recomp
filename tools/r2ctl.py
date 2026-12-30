"""Small remote control for playing Runaway 2 on the native port from the command line (windowed, through the game folder's dgVoodoo).
The game runs HIDDEN (window off screen, never activated): the real mouse, keyboard and screen are never touched, everything is window messages.
  python -I tools/r2ctl.py start            start the native port and remember its pid
  python -I tools/r2ctl.py shot NAME        screenshot of the game window -> build/r2play/NAME.png
  python -I tools/r2ctl.py click X Y [r]    move to X,Y (game client pixels) and click (r = right button)
  python -I tools/r2ctl.py move X Y         move only
  python -I tools/r2ctl.py key NAME         esc | space | enter | f1 ... | a single character
  python -I tools/r2ctl.py stop             stop the game that was started here (by pid)
"""
import os as _os; _REPO = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))).replace(chr(92), '/')
import ctypes, ctypes.wintypes as W, os, re, subprocess, sys, time
from PIL import Image

ROOT = (_REPO + '/')
GAME = 'C:/Games/Runaway 2 - The Dream of the Turtle'
OUT = ROOT + 'build/r2play/'
PIDF = OUT + 'pid.txt'
os.makedirs(OUT, exist_ok=True)
u32 = ctypes.windll.user32; u32.SetProcessDPIAware()
WM_MOUSEMOVE, WM_LBUTTONDOWN, WM_LBUTTONUP, WM_RBUTTONDOWN, WM_RBUTTONUP, WM_KEYDOWN, WM_KEYUP, WM_CHAR = 0x200, 0x201, 0x202, 0x204, 0x205, 0x100, 0x101, 0x102
VK = {'esc': 0x1b, 'space': 0x20, 'enter': 0x0d, 'tab': 0x09, 'left': 0x25, 'up': 0x26, 'right': 0x27, 'down': 0x28}
for i in range(1, 13): VK['f%d' % i] = 0x6f + i


def pid():
    return int(open(PIDF).read()) if os.path.exists(PIDF) else 0


def hwnd():
    p = pid(); found = []
    cb = ctypes.WINFUNCTYPE(ctypes.c_bool, W.HWND, W.LPARAM)

    def each(h, _):
        q = W.DWORD(); u32.GetWindowThreadProcessId(h, ctypes.byref(q))
        if q.value == p and u32.IsWindowVisible(h): found.append(h)
        return True
    u32.EnumWindows(cb(each), 0)
    def area(h):
        r = W.RECT(); u32.GetWindowRect(h, ctypes.byref(r)); return (r.right - r.left) * (r.bottom - r.top)
    return max(found, key=area) if found else 0


def post(msg, wp, lp):
    u32.PostMessageW(hwnd(), msg, wp, lp)


WRAPPER = ('DDraw.dll', 'D3DImm.dll', 'dgVoodoo.conf')      # dgVoodoo, parked as *.dgvoodoo-off in the game folder, in place only while testing


def wrapper(on):
    for f in WRAPPER:
        p = GAME + '/' + f; src = p + '.dgvoodoo-off'
        if not os.path.exists(src): continue
        if not on:
            if os.path.exists(p): os.remove(p)
            continue
        d = open(src, 'rb').read()
        if f.endswith('.conf'):      # windowed whatever the game asks (no resolution change), no captured pointer
            for k in (b'AppControlledScreenMode', b'CaptureMouse'): d = re.sub(rb'(?m)^(' + k + rb'\s*=\s*)true', rb'\g<1>false', d)
        open(p, 'wb').write(d)


def xy(x, y): return (y << 16) | x


def move(x, y, buttons=0): post(WM_MOUSEMOVE, buttons, xy(x, y))


def press(x, y, right=False, hold=0.3):
    post(WM_RBUTTONDOWN if right else WM_LBUTTONDOWN, 2 if right else 1, xy(x, y)); time.sleep(hold); post(WM_RBUTTONUP if right else WM_LBUTTONUP, 0, xy(x, y))


def grab():      # the window is off screen: ask it to paint itself (PW_RENDERFULLCONTENT) instead of reading the screen
    g = ctypes.windll.gdi32; h = hwnd(); r = W.RECT(); u32.GetClientRect(h, ctypes.byref(r)); w, ht = r.right, r.bottom
    u32.GetDC.restype = W.HDC; g.CreateCompatibleDC.restype = W.HDC; g.CreateCompatibleBitmap.restype = W.HBITMAP
    g.CreateCompatibleDC.argtypes = [W.HDC]; g.CreateCompatibleBitmap.argtypes = [W.HDC, ctypes.c_int, ctypes.c_int]; g.SelectObject.argtypes = [W.HDC, W.HGDIOBJ]
    u32.PrintWindow.argtypes = [W.HWND, W.HDC, W.UINT]; g.GetDIBits.argtypes = [W.HDC, W.HBITMAP, W.UINT, W.UINT, ctypes.c_void_p, ctypes.c_void_p, W.UINT]
    sc = u32.GetDC(None); dc = g.CreateCompatibleDC(sc); bm = g.CreateCompatibleBitmap(sc, w, ht); g.SelectObject(dc, bm)
    u32.PrintWindow(h, dc, 3)
    bi = ctypes.create_string_buffer(__import__('struct').pack('<IiiHHIIiiII', 40, w, -ht, 1, 32, 0, 0, 0, 0, 0, 0)); buf = ctypes.create_string_buffer(w * ht * 4)
    g.GetDIBits(dc, bm, 0, ht, buf, bi, 0)
    g.DeleteObject(W.HBITMAP(bm)); g.DeleteDC(W.HDC(dc)); u32.ReleaseDC(None, W.HDC(sc))
    return Image.frombuffer('RGB', (w, ht), buf.raw, 'raw', 'BGRX', 0, 1)


def main():
    a = sys.argv[1:]
    if not a: sys.exit(__doc__)
    c = a[0]
    if c in ('move', 'click', 'drag', 'inv', 'key', 'shot', 'burst') and not hwnd(): sys.exit('no game window: nothing done')
    if c == 'start':
        wrapper(True)
        env = dict(os.environ); env['RUNAWAY_GAME'] = GAME; env['RUNAWAY_WATCH'] = '1'; env['RUNAWAY_HIDDEN'] = '1'
        pr = subprocess.Popen([(_REPO + '_r2' + '/build/runaway2_native.exe')], cwd=GAME, env=env, stdout=open(OUT + 'game.log', 'w'), stderr=subprocess.STDOUT)
        open(PIDF, 'w').write(str(pr.pid)); print('pid', pr.pid)
    elif c == 'stop':
        p = pid()
        if p: subprocess.run(['taskkill', '/F', '/PID', str(p)], capture_output=True); os.remove(PIDF); print('stopped', p); time.sleep(1); wrapper(False)
    elif c == 'shot':
        im = grab(); im.save(OUT + a[1] + '.png'); print(OUT + a[1] + '.png', *im.size)
    elif c in ('click', 'move'):
        x, y = int(a[1]), int(a[2]); right = len(a) > 3 and a[3] == 'r'
        move(x + 1, y); move(x, y); time.sleep(0.1)
        if c == 'click':
            time.sleep(float(os.environ.get('R2HOVER', '1.0')))     # the game looks at the pointer at a low rate: let it see the new position first
            press(x, y, right, float(os.environ.get('R2HOLD', '0.3')))
    elif c == 'drag':      # drag X1 Y1 X2 Y2: press at A, move slowly, release on B
        x1, y1, x2, y2 = (int(v) for v in a[1:5]); move(x1, y1); time.sleep(1.5)
        post(WM_LBUTTONDOWN, 1, xy(x1, y1)); time.sleep(0.8)
        for i in range(1, 21):
            move(x1 + (x2 - x1) * i // 20, y1 + (y2 - y1) * i // 20, 1); time.sleep(0.15)
        time.sleep(1.5); post(WM_LBUTTONUP, 0, xy(x2, y2))
    elif c == 'inv':      # toggle the inventory: the bar only appears after the pointer rested at the top edge
        move(512, 5); time.sleep(1.6); move(350, 40); time.sleep(0.8); press(350, 40, hold=0.12); time.sleep(1.5)
    elif c == 'burst':      # burst NAME N [DT]: N screenshots DT seconds apart, one contact sheet of the caption band + scene
        n = int(a[2]); dt = float(a[3]) if len(a) > 3 else 1.0; ims = []
        for i in range(n):
            ims.append(grab().resize((384, 288))); time.sleep(dt)
        sh = Image.new('RGB', (384 * 4, 288 * ((n + 3) // 4)))
        for i, im in enumerate(ims): sh.paste(im, ((i % 4) * 384, (i // 4) * 288))
        sh.save(OUT + a[1] + '.png'); print(OUT + a[1] + '.png')
    elif c == 'key':
        k = a[1].lower()
        v = VK.get(k) or ord(k.upper())
        post(WM_KEYDOWN, v, 1); time.sleep(0.08); post(WM_KEYUP, v, 0xC0000001)
        if len(k) == 1: post(WM_CHAR, ord(k), 1)


if __name__ == "__main__":
    main()
