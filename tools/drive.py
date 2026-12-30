"""Drive the ORIGINAL Runaway.exe or the native build with the SAME external script and record the game state and screenshots.
Usage: python -I tools/drive.py orig|native END_SECONDS NAME
Output: build/cmp/NAME/{state.jsonl, events.log, shot_SSS.png}.  Input script: build/objscript_full.txt.  Start state: save slot 4.
The driver only reads the game's memory, moves the cursor and posts window messages, so both games get exactly the same treatment (the full screen is used)."""
import os as _os; _REPO = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))).replace(chr(92), '/')
import bisect, ctypes, ctypes.wintypes as W, gzip, json, os, struct, subprocess, sys, time
from PIL import ImageGrab

ROOT = (_REPO + '/')
GAME = 'C:/Games/Runaway - A Road Adventure'
which, END, name = sys.argv[1], float(sys.argv[2]), sys.argv[3]
out = ROOT + 'build/cmp/%s/' % name
os.makedirs(out, exist_ok=True)
k32 = ctypes.windll.kernel32; u32 = ctypes.windll.user32
u32.SetProcessDPIAware(); ctypes.windll.winmm.timeBeginPeriod(1)
logf = open(out + 'events.log', 'w')


def log(*a):
    logf.write(' '.join(str(v) for v in a) + '\n'); logf.flush()


def kill():
    for im in ('Runaway.exe', 'runaway_cmp.exe', 'runaway_native.exe'):
        subprocess.run(['taskkill', '/F', '/IM', im], capture_output=True)


kill(); time.sleep(2)
home = W.POINT(); u32.GetCursorPos(ctypes.byref(home))            # given back at the end
env = dict(os.environ, __COMPAT_LAYER='RunAsInvoker')          # no elevation prompt: the game runs with the driver's own rights
env.pop('NATIVE_QUIET', None)
env['NATIVE_FIXRAND'] = '1'                                    # same random draws as the patched original (below)
os.environ['__COMPAT_LAYER'] = 'RunAsInvoker'                  # CreateProcess looks at the caller's environment
if which == 'orig':
    proc = subprocess.Popen([GAME + '/runaway_cmp.exe'], cwd=GAME, env=env)
else:
    for f in ('script.txt', 'objscript.txt', 'replay.txt'):      # the built-in replayer must stay off
        if os.path.exists(ROOT + 'build/' + f): os.replace(ROOT + 'build/' + f, ROOT + 'build/' + f + '.off')
    with open(out + 'game.log', 'w') as gl:
        proc = subprocess.Popen([ROOT + 'build/runaway_native.exe'], cwd=GAME, env=env, stdout=gl, stderr=subprocess.STDOUT)
h = k32.OpenProcess(0x0008 | 0x0010 | 0x0020 | 0x0400, False, proc.pid)
COUNTS, COUNTS_SIZE = 0x50000000, 0x1000000                    # per call site draw counters, in both games


def rd(addr, n):
    buf = ctypes.create_string_buffer(n); got = ctypes.c_size_t()
    if not k32.ReadProcessMemory(h, ctypes.c_void_p(addr), buf, n, ctypes.byref(got)): return b'\0' * n
    return buf.raw


def wr(addr, data):
    got = ctypes.c_size_t()
    if not k32.WriteProcessMemory(h, ctypes.c_void_p(addr), data, len(data), ctypes.byref(got)): kill(); sys.exit('cannot write %x' % addr)


k32.VirtualAllocEx.restype = ctypes.c_void_p
k32.VirtualAllocEx.argtypes = [W.HANDLE, ctypes.c_void_p, ctypes.c_size_t, W.DWORD, W.DWORD]


def fix_rand():
    # the original's rand becomes: n = ++count[return address]; return (n * 0x9e3779b1) >> 17   (same as native_rand in native/native_hand.c)
    stub = k32.VirtualAllocEx(h, None, 0x1000, 0x3000, 0x40)
    tbl = struct.pack('<I', COUNTS)
    wr(stub, bytes.fromhex('8b0424' '25ffff3f00' '8b0c85') + tbl + bytes.fromhex('41' '890c85') + tbl + bytes.fromhex('69c1b179379e' 'c1e811' 'c3'))
    old = W.DWORD()
    k32.VirtualProtectEx(h, ctypes.c_void_p(0x590ad0), 5, 0x40, ctypes.byref(old))
    wr(0x590ad0, bytes([0xe9]) + struct.pack('<i', stub - (0x590ad0 + 5)))


def u8(a): return rd(a, 1)[0]
def u16(a): return struct.unpack('<H', rd(a, 2))[0]
def s16(a): return struct.unpack('<h', rd(a, 2))[0]
def u32m(a): return struct.unpack('<I', rd(a, 4))[0]


hwnd = 0
EnumProc = ctypes.WINFUNCTYPE(ctypes.c_bool, W.HWND, W.LPARAM)


def find_window():
    found = []

    def cb(w, l):
        pid = W.DWORD(); u32.GetWindowThreadProcessId(w, ctypes.byref(pid))
        cls = ctypes.create_unicode_buffer(64); u32.GetClassNameW(w, cls, 64)
        if pid.value == proc.pid and cls.value == 'VENTANA_BASE': found.append(w)
        return True
    u32.EnumWindows(EnumProc(cb), 0)
    return found[0] if found else 0


for _ in range(80):
    time.sleep(0.25); hwnd = find_window()
    if hwnd: break
if not hwnd: kill(); sys.exit('no game window')
t_launch = time.time()
time.sleep(2)
k32.VirtualAllocEx(h, COUNTS, COUNTS_SIZE, 0x3000, 4)         # the native may have done it already; the clearing below checks
if which == 'orig': fix_rand()
u32.ShowWindow(hwnd, 6); time.sleep(1); u32.ShowWindow(hwnd, 9); u32.SetForegroundWindow(hwnd)


def move(x, y):
    # the real cursor goes where the posted messages say: otherwise Windows' own WM_MOUSEMOVE can overwrite the position before the click
    p = W.POINT(x, y); u32.ClientToScreen(hwnd, ctypes.byref(p)); u32.SetCursorPos(p.x, p.y)
    post(0x200, 0, x, y)


def post(msg, wp=0, x=0, y=0):
    u32.PostMessageW(hwnd, msg, wp, (y << 16) | x)



def click(x, y):
    move(x, y); time.sleep(0.05); post(0x201, 1, x, y); time.sleep(0.1); post(0x202, 0, x, y)


# load save slot 4: wait for the title screen (state 1000), ESC (the game reads it as WM_CHAR) opens the menu, CHARGER, first slot of row 2
while u16(0x6f62f8) != 1000 and time.time() - t_launch < 60: time.sleep(0.05)
time.sleep(4); post(0x102, 27)
time.sleep(4); click(189, 347)
time.sleep(3); click(477, 310)
t = time.time()
while not (u16(0x6f62f8) == 2020 and s16(0x8fe923) == 1075 and s16(0x8fe925) == 599):
    time.sleep(0.005)
    if time.time() - t > 30:
        ImageGrab.grab().save(out + 'load_failed.png'); kill()
        sys.exit('save 4 did not load: room %d hero %d,%d' % (u16(0x6f62f8), s16(0x8fe923), s16(0x8fe925)))
wr(COUNTS, bytes(COUNTS_SIZE))                                 # both games start the save with the same draws
t0 = time.perf_counter()
log('LOADED')


def now_ms(): return int((time.perf_counter() - t0) * 1000)


# ---- script ----
ev = []
for line in open(ROOT + 'build/objscript_full.txt'):
    f = line.split()
    if len(f) < 3 or line.startswith('@') or f[1] not in ('o', 'O', 'c', 'C', 'i', 'w'): continue
    v = [int(a) for a in f[2:]] + [0] * 6
    ev.append((int(f[0]), f[1], v))


def cursor(): return u8(0x6db290)


# the recording the script comes from: which cursor the player saw just before each click
REC = [r for r in map(json.loads, gzip.open(ROOT + 'recordings/chapitre1/state.jsonl.gz', 'rt')) if 'cursor' in r]
REC_T = [r['t'] for r in REC]
T0 = 580.0                      # recording time of the script's zero


def recorded(ms): return REC[max(0, bisect.bisect_right(REC_T, T0 + ms / 1000) - 1)]


# right clicks that put a held item back (the script only knows the left clicks and the verb choices)
DROPS = [int((r['t'] - T0) * 1000) for q, r in zip(REC, REC[1:]) if r.get('r') and not q.get('r') and q['held'] and r['t'] >= T0]


def mouse_obj(x, y):
    mp, w = u32m(0xa85968), u16(0x7fe616)
    zx, zy = x + s16(0x691134), s16(0x809c34) - 0x54 + y
    if not mp or zx < 0 or zy < 0 or zx >= w: return -1
    return u8(mp + zx + zy * w)


# ---- sampling ----
def real_cursor():
    p = W.POINT(); u32.GetCursorPos(ctypes.byref(p)); return [p.x, p.y]


state = open(out + 'state.jsonl', 'w')
last_sample = -1000; next_shot = 0
mt, mpos = 0, None
evn, evt = 0, 0          # number and time of the last press: compare.py lines the runs up on it


def sample(ms):
    global last_sample, next_shot, mt, mpos
    pos = (s16(0x8fe923), s16(0x8fe925))
    if pos != mpos: mpos, mt = pos, ms
    if ms - last_sample >= 40:
        last_sample = ms
        a = rd(0x8fe920, 8)
        n = u8(0x9dcd6a)
        rec = {'t': ms / 1000, 'ev': evn, 'dt': (ms - evt) / 1000, 'room': u16(0x6f62f8), 'x': pos[0], 'y': pos[1], 'heading': a[1], 'frame': a[2], 'cam': [s16(0x691134), s16(0x809c34)],
               'cursor': cursor(), 'mouse': [s16(0x809c10), s16(0x809c0a)], 'real': real_cursor(), 'held': u8(0x951598), 'inv': list(rd(0x809c40, 25)[1:1 + min(n, 24)]), 'flags': rd(0x9d4400, 0x100).hex()}
        state.write(json.dumps(rec) + '\n')
    if ms >= next_shot:
        ImageGrab.grab().save(out + 'shot_%03d.png' % (next_shot // 1000))
        next_shot += 5000


def wait_ms(d):
    end = now_ms() + d
    while now_ms() < end: sample(now_ms()); time.sleep(0.004)


# One event at a time; the script clock stops only when the game keeps us waiting (room change, hero still moving, verb not ready).
shift = 0
last_right = -10000


def clock(): return now_ms() - shift


def run_until(script_ms):
    last = None
    while clock() < script_ms and now_ms() < (END + 150) * 1000:
        # with an item in hand the mouse path matters, not only the clicks (leaving the bag closes it): follow the recorded one
        if u8(0x951598):
            r = recorded(clock())
            if r['held'] and (r['mx'], r['my']) != last: last = (r['mx'], r['my']); move(*last)
        while DROPS and DROPS[0] <= clock():
            d = DROPS.pop(0)
            if u8(0x951598) and clock() - d < 2000:
                move(recorded(d)['mx'], recorded(d)['my']); post(0x204, 2); time.sleep(0.1); post(0x205)
                log('DROP right click at', d)
        sample(now_ms()); time.sleep(0.004)


failed = False
for ms, kind, v in ev:
    if failed or ms > END * 1000: break
    if kind == 'w':
        run_until(ms)
        start = now_ms()
        while u16(0x6f62f8) != v[0] and now_ms() - start < v[1] * 1000: wait_ms(4)
        shift += now_ms() - start
        if u16(0x6f62f8) != v[0]: log('WAITFAIL room', v[0], 'now', u16(0x6f62f8), 'at', clock()); failed = True
        else: log('ROOM', v[0], 'at', clock())
        continue
    if kind == 'i':
        run_until(ms - 700)
        start = now_ms()
        while now_ms() - mt < v[0] and now_ms() - start < 60000: wait_ms(4)
        late = clock() - ms
        if late > 100: shift += late - 100; log('HELD back by the hero', late, 'ms at', ms)
        continue
    is_obj = kind in 'oO'
    verb = v[1] if is_obj else v[2]
    px, py = (v[2], v[3]) if is_obj else (v[0], v[1])
    gap, cam = v[4], v[5]
    run_until(ms - (700 if verb else 250))
    if cam:
        d = cam - 1 - s16(0x691134)
        if d and -48 <= d <= 48 and 0x54 <= py <= 0x2ab and 0 <= px + d < 1024: px += d; log('CAMFIX', d, 'at', ms)
    move(px, py)
    wait_ms(250)
    tries = 0
    while verb and cursor() not in (0, verb) and u8(0x951598) == 0 and tries < (8 if is_obj else 4):
        if not is_obj and not 1 <= cursor() <= 4: break
        post(0x204, 2); time.sleep(0.1); post(0x205); tries += 1; last_right = now_ms()
        log('VERB right click at', ms, 'cursor', cursor(), 'wanted', verb)
        wait_ms(400)
    run_until(ms)
    while now_ms() - last_right < 300: wait_ms(4)
    # a plain click made with a verb cursor in the recording: wait for that cursor (a longer spoken line may still be running)
    before = recorded(ms - 200)
    if not is_obj and 1 <= before['cursor'] <= 4 and not before['held'] and cursor() != before['cursor']:
        start = now_ms()
        while cursor() != before['cursor'] and now_ms() - start < 12000:
            move(px, py); wait_ms(500)          # the game puts the cursor back where it was when a line ends
        log('WAITED', now_ms() - start, 'ms for cursor', before['cursor'], 'at', ms, 'got', cursor())
    late = clock() - ms
    if late > 100: shift += late - 100
    log('PRESS', ms, px, py, 'obj', mouse_obj(px, py), 'cur', cursor(), 'cam', s16(0x691134), 'hero', s16(0x8fe923))
    t_press = now_ms(); evn += 1; evt = t_press
    move(px, py)
    post(0x201, 1, px, py); wait_ms(120); post(0x202, 0, px, py)
    if kind in 'OC':
        while now_ms() - t_press < (gap or 180): wait_ms(4)
        post(0x201 if gap > 500 else 0x203, 1, px, py); wait_ms(120); post(0x202, 0, px, py)
if not failed: run_until(END * 1000)
state.close()
# who drew random numbers, and how often (call site -> count): tells where two runs stop drawing alike
raw = rd(COUNTS, COUNTS_SIZE)
with open(out + 'rand.txt', 'w') as rf:
    for i, n in enumerate(memoryview(raw).cast('I')):
        if n: rf.write('%06x %d' % (i, n) + chr(10))
kill()
u32.SetCursorPos(home.x, home.y)
print('done: %s %.1f s%s' % (name, now_ms() / 1000, ' (WAITFAIL)' if failed else ''))
