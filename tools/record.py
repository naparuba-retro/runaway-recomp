"""Record a play session of the ORIGINAL Runaway.exe: the screen (ffmpeg, mp4), the mouse (position/buttons) and the game's own
variables read from the process memory every 40 ms (room, hero position/scale/heading/frame, camera, held item, cursor, inventory,
story flags). Output: recordings/<name>/{screen.mp4, state.jsonl}. The memory addresses are the original's fixed addresses.
Usage: python tools/record.py NAME [seconds]   (Ctrl+C or the time limit stops it)"""
import ctypes, ctypes.wintypes as W, json, os, subprocess, sys, time, struct
k32 = ctypes.windll.kernel32; u32 = ctypes.windll.user32
name = sys.argv[1] if len(sys.argv) > 1 else time.strftime('%Y%m%d-%H%M%S')
limit = float(sys.argv[2]) if len(sys.argv) > 2 else 1e9
out = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'recordings', name)
os.makedirs(out, exist_ok=True)
# start from a clean game: close any running copy (this script runs elevated, so it may)
subprocess.run(['taskkill', '/F', '/IM', 'Runaway.exe'], capture_output=True)
time.sleep(1)
# find the process
import subprocess as sp
pid = None
for l in sp.run(['tasklist', '/fi', 'imagename eq Runaway.exe', '/fo', 'csv', '/nh'], capture_output=True, text=True).stdout.splitlines():
    p = l.replace('"', '').split(',')
    if len(p) > 1 and p[0].lower() == 'runaway.exe': pid = int(p[1])
if not pid:                                           # the game asks for elevation, so this script must run elevated and starts it itself
    GAME = r'C:\Games\Runaway - A Road Adventure'
    subprocess.Popen([GAME + r'\Runaway.exe'], cwd=GAME)
    for _ in range(60):
        time.sleep(0.5)
        for l in sp.run(['tasklist', '/fi', 'imagename eq Runaway.exe', '/fo', 'csv', '/nh'], capture_output=True, text=True).stdout.splitlines():
            p = l.replace('"', '').split(',')
            if len(p) > 1 and p[0].lower() == 'runaway.exe': pid = int(p[1])
        if pid: break
    time.sleep(3)
if not pid: sys.exit('Runaway.exe did not start')
h = k32.OpenProcess(0x0010 | 0x0400, False, pid)           # VM_READ | QUERY_INFORMATION
if not h: sys.exit('cannot open the process (run as the same user)')
def rd(addr, n):
    buf = ctypes.create_string_buffer(n); got = ctypes.c_size_t()
    if not k32.ReadProcessMemory(h, ctypes.c_void_p(addr), buf, n, ctypes.byref(got)): return None
    return buf.raw
def u16(b, o): return struct.unpack_from('<H', b, o)[0]
def s16(b, o): return struct.unpack_from('<h', b, o)[0]
# window rect (for mouse -> client coordinates)
hwnd = u32.FindWindowW(None, 'Runaway')
rect = W.RECT(); u32.GetClientRect(hwnd, ctypes.byref(rect)); pt = W.POINT(0, 0); u32.ClientToScreen(hwnd, ctypes.byref(pt))
time.sleep(1); hwnd = u32.FindWindowW(None, 'Runaway')
for _ in range(20):                                        # bring a minimized game window back
    if u32.IsIconic(hwnd): u32.ShowWindow(hwnd, 9); u32.SetForegroundWindow(hwnd); time.sleep(0.5)
    else: break
u32.GetClientRect(hwnd, ctypes.byref(rect)); u32.ClientToScreen(hwnd, ctypes.byref(pt))
if rect.right < 100: sys.exit('the game window is minimized or has no size')
print('window', hwnd, 'client', rect.right, rect.bottom, 'at', pt.x, pt.y)
fm = subprocess.Popen(['ffmpeg', '-y', '-v', 'error', '-f', 'gdigrab', '-framerate', '25', '-offset_x', str(pt.x), '-offset_y', str(pt.y),
                       '-video_size', '%dx%d' % (rect.right, rect.bottom), '-i', 'desktop', '-c:v', 'libx264', '-preset', 'ultrafast', '-crf', '20',
                       os.path.join(out, 'screen.mp4')], stdin=subprocess.PIPE)
f = open(os.path.join(out, 'state.jsonl'), 'w')
t0 = time.time(); n = 0
print('recording to', out, '- play now; Ctrl+C to stop')
try:
    while time.time() - t0 < limit:
        t = time.time() - t0
        cur = W.POINT(); u32.GetCursorPos(ctypes.byref(cur))
        rec = {'t': round(t, 3), 'mx': cur.x - pt.x, 'my': cur.y - pt.y, 'l': bool(u32.GetAsyncKeyState(1) & 0x8000), 'r': bool(u32.GetAsyncKeyState(2) & 0x8000)}
        a = rd(0x8fe920, 0x40)                                   # hero record: heading/frame/x/y/scale ...
        if a:
            rec['hero'] = {'u0': a[0], 'heading': a[1], 'frame': a[2], 'x': s16(a, 3), 'y': s16(a, 5), 'box': [s16(a, 0xf), s16(a, 0x11), s16(a, 0x13), s16(a, 0x15)], 'w': u16(a, 0x1b), 'h': u16(a, 0x19), 'scale': u16(a, 0x1d)}
        b = rd(0x6f62f8, 2); c = rd(0x691134, 2); d = rd(0x809c34, 2)
        if b and c and d: rec['room'] = u16(b, 0); rec['cam'] = [s16(c, 0), s16(d, 0)]
        m = rd(0x809c0a, 8)
        if m: rec['game_mouse'] = [u16(m, 6), u16(m, 0)]
        s = rd(0x951598, 1); cu = rd(0x6db290, 1); ic = rd(0x9dcd6a, 1); iv = rd(0x809c40, 24)
        if s and cu and ic and iv: rec['held'] = s[0]; rec['cursor'] = cu[0]; rec['inv'] = list(iv[1:1 + ic[0]])
        fl = rd(0x9d4400, 0x100)
        if fl: rec['flags'] = fl.hex()
        sp_ = rd(0xa83cc0, 0x1f * 4)                              # first hero sprite records of the current path
        if sp_: rec['rec'] = sp_.hex()
        f.write(json.dumps(rec) + '\n'); n += 1
        time.sleep(max(0, 0.04 - ((time.time() - t0) - t)))
except KeyboardInterrupt: pass
f.close()
try: fm.stdin.write(b'q'); fm.stdin.flush(); fm.wait(timeout=10)
except Exception: fm.kill()
print('saved', n, 'samples')
