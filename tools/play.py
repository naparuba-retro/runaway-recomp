"""Play the native build by hand from the command line, window never shown (the PC stays usable).
  python -I tools/play.py run                      start the game and wait for it (run it in the background)
  python -I tools/play.py state                    room, hero, cursor, inventory, clickable objects with their names
  python -I tools/play.py shot FILE.png
  python -I tools/play.py do 'CMD; CMD; ...'       CMD: click X Y | right | move X Y | key CODE | char CODE | sleep S | idle | room N | state
                                                   | act CODE VERB (click object CODE with cursor VERB: 1 look, 2 act, 3 talk, 4 exit; 'dact' = double click)
  python -I tools/play.py stop
Screen coordinates are the game's 1024x768 ones.  Every press is appended to build/play_journal.txt with the state it was made in."""
import os as _os; _REPO = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))).replace(chr(92), '/')
import ctypes, ctypes.wintypes as W, json, os, re, struct, subprocess, sys, time

ROOT = (_REPO + '/build/')
GAME = os.environ.get('RUNAWAY_GAME', 'C:/Games/Runaway - A Road Adventure')
k32 = ctypes.windll.kernel32; u32 = ctypes.windll.user32
u32.SetProcessDPIAware()


def prepare_orig(pid, hwnd_of):
    """the ORIGINAL game in a hidden window: its SetCursorPos does nothing (the real mouse stays the user's), its rand counts per call site (as NATIVE_FIXRAND)"""
    h = k32.OpenProcess(0x0008 | 0x0010 | 0x0020 | 0x0400, False, pid)
    k32.VirtualAllocEx.restype = ctypes.c_void_p
    k32.VirtualAllocEx.argtypes = [W.HANDLE, ctypes.c_void_p, ctypes.c_size_t, W.DWORD, W.DWORD]

    def wr(addr, data):
        got = ctypes.c_size_t(); old = W.DWORD()
        k32.VirtualProtectEx(h, ctypes.c_void_p(addr), len(data), 0x40, ctypes.byref(old))
        if not k32.WriteProcessMemory(h, ctypes.c_void_p(addr), data, len(data), ctypes.byref(got)): kill(); sys.exit('cannot write %x' % addr)
    import pefile
    pe = pefile.PE(GAME + '/Runaway.exe')
    slot = {i.name: i.address for d in pe.DIRECTORY_ENTRY_IMPORT for i in d.imports if i.name}[b'SetCursorPos']
    stub = k32.VirtualAllocEx(h, None, 0x1000, 0x3000, 0x40)
    wr(stub, bytes.fromhex('b801000000' 'c20800'))
    wr(slot, struct.pack('<I', stub))
    counts = k32.VirtualAllocEx(h, 0x50000000, 0x1000000, 0x3000, 4)
    if counts != 0x50000000: kill(); sys.exit('no room for the draw counters')
    tbl = struct.pack('<I', 0x50000000)
    wr(stub + 64, bytes.fromhex('8b0424' '25ffff3f00' '8b0c85') + tbl + bytes.fromhex('41' '890c85') + tbl + bytes.fromhex('69c1b179379e' 'c1e811' 'c3'))
    wr(0x590ad0, bytes([0xe9]) + struct.pack('<i', stub + 64 - (0x590ad0 + 5)))


def find_window(pid):
    found = []

    def cb(w, l):
        p = W.DWORD(); u32.GetWindowThreadProcessId(w, ctypes.byref(p))
        cls = ctypes.create_unicode_buffer(64); u32.GetClassNameW(w, cls, 64)
        if p.value == pid and cls.value == 'VENTANA_BASE': found.append(w)
        return True
    u32.EnumWindows(ctypes.WINFUNCTYPE(ctypes.c_bool, W.HWND, W.LPARAM)(cb), 0)
    return found[0] if found else 0


def speed_up_orig(p, speed):
    """RUNAWAY_SPEED for the original: it was started suspended; shorten the period of its 10 ms game timer (push 10 at 0x406677), let it go"""
    h = k32.OpenProcess(0x1F0FFF, False, p.pid); b = ctypes.create_string_buffer(1); got = ctypes.c_size_t(); old = W.DWORD()
    k32.ReadProcessMemory(h, ctypes.c_void_p(0x406678), b, 1, ctypes.byref(got))
    if b.raw == bytes([10]):
        k32.VirtualProtectEx(h, ctypes.c_void_p(0x406678), 1, 0x40, ctypes.byref(old))
        k32.WriteProcessMemory(h, ctypes.c_void_p(0x406678), bytes([max(1, 10 // speed)]), 1, ctypes.byref(got))
        k32.VirtualProtectEx(h, ctypes.c_void_p(0x406678), 1, old, ctypes.byref(old))
        print('original sped up x%d' % speed, flush=True)
    else: print('original not sped up: unexpected byte', b.raw, flush=True)
    ctypes.windll.ntdll.NtResumeProcess(h); k32.CloseHandle(h)


def run(which='native'):
    kill(); time.sleep(1)
    for f in ('objscript.txt', 'replay.txt'):                  # the built-in replayer must stay off
        if os.path.exists(ROOT + f): os.replace(ROOT + f, ROOT + f + '.off')
    open(ROOT + 'script.txt', 'w').write('# tools/play.py: its presence only tells the game not to pause or move the mouse\n')
    si = subprocess.STARTUPINFO(); si.dwFlags = subprocess.STARTF_USESHOWWINDOW; si.wShowWindow = 7
    env = dict(os.environ, NATIVE_QUIET='1', NATIVE_FIXRAND='1', __COMPAT_LAYER='RunAsInvoker')
    os.environ['__COMPAT_LAYER'] = 'RunAsInvoker'
    exe = GAME + '/runaway_cmp.exe' if which == 'orig' else ROOT + 'runaway_native.exe'
    conf, saved = GAME + '/dgVoodoo.conf', None
    full = which == 'orig' and os.environ.get('ORIG_FULL')   # ORIG_FULL=1: the original as it is, full screen on the real display (the user stays away)
    if which == 'orig' and not full:                          # windowed while it starts, then off the screen: the real mouse must not reach it
        saved = open(conf, 'rb').read()
        open(ROOT + 'dgVoodoo.conf.user', 'wb').write(saved)
        open(conf, 'wb').write(re.sub(rb'(?m)^(FullScreenMode\s*=\s*)true', rb'\1false', saved))
    speed = max(1, min(10, int(os.environ.get('RUNAWAY_SPEED') or 1)))
    open(ROOT + 'play.speed', 'w').write(str(speed))
    held = 4 if which == 'orig' and speed > 1 else 0            # CREATE_SUSPENDED
    with open(ROOT + 'play.log', 'w') as out:
        p = subprocess.Popen([exe], cwd=GAME, stdout=out, stderr=subprocess.STDOUT, startupinfo=si, env=env, creationflags=held)
        if held: speed_up_orig(p, speed)
        open(ROOT + 'play.pid', 'w').write(str(p.pid))
        if not os.environ.get('NOWATCH'): subprocess.Popen([sys.executable, '-I', ROOT + '../tools/watchdog.py', str(p.pid)], creationflags=0x00000008 | 0x00000200, close_fds=True)   # detached: ends the game if nobody drives it
        if full: print('game ended with', p.wait()); return
        if which == 'orig':
            hwnd = 0
            while not hwnd and p.poll() is None: time.sleep(0.1); hwnd = find_window(p.pid)
            try:
                prepare_orig(p.pid, hwnd)
                start = time.time()
                SHOW = os.environ.get('ORIG_SHOW')                     # leave a strip on screen: off screen, the display waits differently
                while p.poll() is None:                        # the game must believe it is active (its logos wait for that)
                    u32.SetWindowPos(hwnd, -1 if SHOW else 0, -1000 if SHOW else -4000, 0 if SHOW else -4000, 0, 0, 0x11 if SHOW else 0x15)   # no size, no activation
                    if u32.GetForegroundWindow() != hwnd: u32.PostMessageW(hwnd, 0x1c, 1, 0); u32.PostMessageW(hwnd, 6, 1, 0)
                    if saved and time.time() - start > 15: open(conf, 'wb').write(saved); saved = None
                    time.sleep(0.5)
            finally:
                if saved: open(conf, 'wb').write(saved)
        print('game ended with', p.wait())


def kill():                                       # only the game started from here (play.pid), never one the user runs
    try: pid = int(open(ROOT + 'play.pid').read())
    except (OSError, ValueError): return
    for im in ('runaway_native.exe', 'runaway_cmp.exe'):
        subprocess.run(['taskkill', '/F', '/FI', 'PID eq %d' % pid, '/FI', 'IMAGENAME eq ' + im], capture_output=True)


class Game:
    loading = False

    def __init__(self):
        self.pid = int(open(ROOT + 'play.pid').read())
        self.h = k32.OpenProcess(0x0010 | 0x0400, False, self.pid)
        found = []
        proto = ctypes.WINFUNCTYPE(ctypes.c_bool, W.HWND, W.LPARAM)

        def cb(w, l):
            pid = W.DWORD(); u32.GetWindowThreadProcessId(w, ctypes.byref(pid))
            cls = ctypes.create_unicode_buffer(64); u32.GetClassNameW(w, cls, 64)
            if pid.value == self.pid and cls.value == 'VENTANA_BASE': found.append(w)
            return True
        u32.EnumWindows(proto(cb), 0)
        if not found: sys.exit('the game is not running')
        self.hwnd = found[0]

    def rd(self, addr, n):
        buf = ctypes.create_string_buffer(n); got = ctypes.c_size_t()
        if not k32.ReadProcessMemory(self.h, ctypes.c_void_p(addr), buf, n, ctypes.byref(got)): return bytes(n)
        return buf.raw

    def u8(self, a): return self.rd(a, 1)[0]
    def u16(self, a): return struct.unpack('<H', self.rd(a, 2))[0]
    def s16(self, a): return struct.unpack('<h', self.rd(a, 2))[0]
    def u32(self, a): return struct.unpack('<I', self.rd(a, 4))[0]

    def text(self, a):
        return self.rd(a, 81).split(b'\0')[0].decode('cp850', 'replace').replace('%', "'")

    def room(self): return self.u16(0x6f62f8)
    def cursor(self): return self.u8(0x6db290)
    def held(self): return self.u8(0x951598)
    def hero(self): return (self.s16(0x8fe923), self.s16(0x8fe925))
    def cam(self): return (self.s16(0x691134), self.s16(0x809c34))
    def inventory(self): return list(self.rd(0x809c40, 41)[1:1 + min(self.u8(0x9dcd6a), 40)])
    def item_name(self, i): return self.text(0x6db4d1 + (i - 1) * 81)

    def zones(self):
        """object code -> list of (x, y) screen points, and code -> room-wide bounding box"""
        mp, w, h = self.u32(0xa85968), self.u16(0x7fe616), self.u16(0x7fe60e)
        if not mp or not 0 < w <= 4000 or not 0 < h <= 1400: return {}, {}
        data = self.rd(mp, w * h); code = self.rd(0xac5e20, 256)
        cx, cy = self.cam()
        pts, box = {}, {}
        for zy in range(0, h, 4):
            for zx in range(0, w, 4):
                c = code[data[zx + zy * w]]
                if not c: continue
                b = box.get(c) or [zx, zy, zx, zy]
                box[c] = [min(b[0], zx), min(b[1], zy), max(b[2], zx), max(b[3], zy)]
                x, y = zx - cx, zy - cy + 0x54
                if 0 <= x < 1024 and 0x54 <= y < 0x2ac: pts.setdefault(c, []).append((x, y))
        return pts, box

    def point_of(self, c):
        pts = self.zones()[0].get(c)
        if not pts: return None
        mx = sum(p[0] for p in pts) / len(pts); my = sum(p[1] for p in pts) / len(pts)
        return min(pts, key=lambda p: (p[0] - mx) ** 2 + (p[1] - my) ** 2)

    def state(self):
        pts, box = self.zones()
        inv = ', '.join('%d=%s' % (i, self.item_name(i)) for i in self.inventory())
        print('room %d hero %s cam %s cursor %d held %s' % (self.room(), self.hero(), self.cam(), self.cursor(), self.item_name(self.held()) if self.held() else '-'))
        print('inventory:', inv)
        for c in sorted(box):
            names = [self.text(0x83cce0 + c * 405 + k * 81) for k in range(5)]
            p = self.point_of(c)
            print(' %3d %-5s %s | %s' % (c, 'on' if self.u8(0x9dcea0 + c) else 'OFF', '%d,%d' % p if p else 'offscreen x%d..%d' % (box[c][0], box[c][2]), ' / '.join(n for n in names if n)))

    # ---- input ----
    def post(self, msg, wp=0, x=0, y=0): u32.PostMessageW(self.hwnd, msg, wp, (y << 16) | x)

    def journal(self, kind, **kw):
        rec = dict(t=time.time(), kind=kind, room=self.room(), cursor=self.cursor(), held=self.held(), hero=self.hero(), cam=self.cam(), inv=self.inventory(), **kw)
        open(ROOT + 'play_journal.txt', 'a').write(json.dumps(rec) + '\n')

    def move(self, x, y): self.post(0x200, 0, x, y)

    def click(self, x, y, double=False):
        self.move(x, y); time.sleep(0.3)
        self.journal('dclick' if double else 'click', x=x, y=y)
        self.post(0x201, 1, x, y); time.sleep(0.12); self.post(0x202, 0, x, y)
        if double:
            time.sleep(0.06); self.post(0x203, 1, x, y); time.sleep(0.12); self.post(0x202, 0, x, y)

    def right(self):
        self.journal('right')
        self.post(0x204, 2); time.sleep(0.1); self.post(0x205); time.sleep(0.4)

    def slot(self, item):
        """screen centre of an item in the open bag (grid table of the game, per number of items)"""
        inv = self.inventory()
        cols, x0, y0 = struct.unpack('<3H', self.rd(0x5a6530 + len(inv) * 6, 6))
        i = inv.index(item)
        return x0 + 40 + 96 * (i % cols), y0 + 124 + 96 * (i // cols)

    def take(self, item):
        """open the bag and pick an item up (the bag stays open)"""
        if item not in self.inventory(): print('not carried:', item); return False
        if self.held(): self.right()
        for _ in range(8):                          # the bag does not open while a scene plays
            self.move(362, 40); time.sleep(1.5)     # let the top bar show up: a click before that goes to the room (it can leave it)
            self.click(362, 40); time.sleep(2.5)
            self.click(*self.slot(item)); time.sleep(1.5)
            if self.held() == item: break
            time.sleep(8)
        if self.held() != item: print('could not take', item, '(held %d, cursor %d)' % (self.held(), self.cursor())); return False
        return True

    def close_bag(self):
        self.move(512, 650); time.sleep(1); self.move(900, 730); time.sleep(2.5)

    def shut_bag(self):
        """leave the inventory screen if it is up (DAT_00892704): the top button then reads "continue"."""
        for _ in range(3):
            if not self.u8(0x892704): return
            self.move(362, 40); time.sleep(2); self.click(362, 40); time.sleep(4)

    def fountain(self, item):
        """use an item on Saturne's water fountain (object 10, wherever the camera is: next to it stands Saturne)"""
        if not self.take(item): return False
        self.close_bag()
        p = self.point_of(10)
        if not p: print('the fountain is not on screen'); return False
        self.move(*p); time.sleep(4); self.click(*p); time.sleep(25); self.idle()
        p = self.point_of(10)
        if self.held() and p: self.move(*p); time.sleep(4); self.click(*p); time.sleep(25); self.idle()
        if self.held(): self.right()
        return True

    def menu(self):
        """number of dialogue choices offered: the game waits for one while no line is picked (0xa6912c) and input is on"""
        n = self.u8(0xac6429)
        return n if 0 < n <= 12 and self.u8(0xa85980) and not self.u8(0xa6912c) and not self.u8(0xa35fa2) else 0

    def see(self, c):
        """walk towards an object that is further along the room until the camera shows it (clicks only where no object is)"""
        for _ in range(4):
            if self.point_of(c): return True
            pts, box = self.zones()
            if c not in box: return False
            if self.held(): self.right()
            x = 990 if box[c][0] - self.cam()[0] > 512 else 30
            taken = [p for l in pts.values() for p in l if abs(p[0] - x) < 20]
            y = next((y for y in (600, 640, 560, 500, 660, 440) if all(abs(p[1] - y) > 12 for p in taken)), 600)
            self.click(x, y); self.idle()
        return bool(self.point_of(c))

    def act(self, c, verb, double=False):
        if not self.held(): self.shut_bag()          # a click on the scene means nothing while the inventory is up
        for attempt in range(5):                     # the game may still be finishing what came before
            if self.act_once(c, verb, double): return True
            time.sleep(6)
        return False

    def act_once(self, c, verb, double):
        p = self.point_of(c)
        s = time.time()
        while not p and time.time() - s < 120:       # a cut scene, or the camera still on its way
            alive(); time.sleep(2); p = self.point_of(c)
            if not p and not self.held() and time.time() - s > 15 and self.see(c): p = self.point_of(c)
        if not p: print('object %d is not on screen' % c); return False
        for _ in range(60):                        # the cursor stays 0 while the game is busy: wait, nudging the mouse
            self.move(p[0] + 3, p[1]); time.sleep(0.2); self.move(*p); time.sleep(0.4)
            if self.cursor() or self.held(): break
            time.sleep(0.5)
            p = self.point_of(c) or p                # the camera may have scrolled since
        if not self.held():
            for _ in range(6):
                if self.cursor() in (verb, 0): break
                self.right(); self.move(*p); time.sleep(0.2)
        if not self.held() and self.cursor() != verb:
            print('cursor is %d on object %d, not %d' % (self.cursor(), c, verb)); return False
        self.click(p[0], p[1], double)
        return True

    def idle(self, quiet=2.5, limit=120):
        """wait until the hero stands still, the room stays and the cursor is back"""
        last, since, start = None, time.time(), time.time()
        while time.time() - start < limit:
            alive()
            talking = not self.menu() and (not self.u8(0xa85980) or self.u8(0x6d62d0))     # a scene still plays: a click now is lost
            cur = (self.hero(), self.room(), self.cam(), self.u8(0x5ffbe0), self.cursor() == 0, bool(talking))
            if cur != last: last, since = cur, time.time()
            elif time.time() - since >= quiet and not cur[3] and not talking: return
            time.sleep(0.1)
        print('idle: still busy after %d s' % limit)


def alive():
    """tells the watchdog somebody is still driving (long waits would otherwise look like a dead pilot)"""
    try: open(ROOT + 'play.alive', 'w').close()
    except OSError: pass


def scene(g):
    """the picture the game composes in memory (room and characters), cut to the camera: readable the same way in both games"""
    from PIL import Image
    w, h = g.u16(0x7fe616), g.u16(0x7fe60e)
    data = g.rd(g.u32(0x92cfc8), w * h * 2)
    cx, cy = g.cam()
    return Image.frombytes('RGB', (w, h), data, 'raw', 'BGR;16', w * 2).crop((cx, cy, cx + 1024, cy + 600))


def mark(g, name):
    """a checkpoint of a comparison run: state and picture, under build/cmp/RUN (RUN is in build/cmp/run.txt)"""
    d = ROOT + 'cmp/%s/' % open(ROOT + 'cmp/run.txt').read().strip()
    os.makedirs(d, exist_ok=True)
    rec = dict(mark=name, t=time.time(), room=g.room(), hero=g.hero(), cam=g.cam(), held=g.held(), inv=g.inventory(), flags=g.rd(0x9d4400, 0x100).hex())
    open(d + 'marks.jsonl', 'a').write(json.dumps(rec) + '\n')
    scene(g).save(d + name + '.png')


def shot(path):
    from PIL import Image
    raw = ROOT + 'live.raw'
    if os.path.exists(raw): os.remove(raw)
    open(ROOT + 'live.on', 'w').close()
    try:                                   # the lock of the back buffer fails now and then: wait for a later attempt
        for _ in range(150):
            time.sleep(0.1)
            if os.path.exists(raw) and os.path.getsize(raw) > 16: break
        time.sleep(0.2)
    finally:
        os.remove(ROOT + 'live.on')
    if not os.path.exists(raw): print('no screenshot'); return
    d = open(raw, 'rb').read()
    w, h, pitch, bpp = struct.unpack('<4I', d[:16])
    if bpp == 16: img = Image.frombytes('RGB', (w, h), d[16:16 + h * pitch], 'raw', 'BGR;16', pitch)
    else: img = Image.frombytes('RGB', (w, h), d[16:16 + h * pitch], 'raw', 'BGRX', pitch)
    img.save(path)


def labels(g, path):
    """hover every object on screen and stack the game's own captions (the bar under the picture) next to their codes"""
    from PIL import Image, ImageDraw
    pts = {c: g.point_of(c) for c in g.zones()[1]}
    pts = {c: p for c, p in pts.items() if p}
    strip = Image.new('RGB', (700, 34 * max(1, len(pts))))
    for k, c in enumerate(sorted(pts)):
        g.move(*pts[c]); time.sleep(1.2)
        shot(ROOT + 'label.png')
        d = ImageDraw.Draw(strip)
        d.text((4, 34 * k + 10), '%d @%d,%d cur%d' % (c, pts[c][0], pts[c][1], g.cursor()), fill=(255, 255, 0))
        strip.paste(Image.open(ROOT + 'label.png').crop((162, 682, 862, 716)).crop((0, 0, 560, 34)), (140, 34 * k))
    strip.save(path)


def menu_lines():
    """number of dialogue choices shown under the picture (the little arrow at the left of each line)"""
    from PIL import Image
    shot(ROOT + 'menu.png')
    img = Image.open(ROOT + 'menu.png').convert('L')
    n = 0
    black = lambda y: max(img.crop((800, y, 1020, y + 16)).tobytes()) < 30      # the choices stand on a black panel, not on the picture
    while n < 5 and black(606 + 28 * n) and sum(1 for p in img.crop((1, 606 + 28 * n, 10, 622 + 28 * n)).tobytes() if p > 90) >= 6: n += 1
    return n


def talk(g, limit=40):
    """answer a conversation: always the first line offered, until no choice comes back; prints how many lines were offered"""
    chosen = []
    room = g.room()                                     # the close-up of the conversation, or the scene itself
    last = time.time()
    while len(chosen) < limit and time.time() - last < 100:
        alive()
        if g.room() != room:
            time.sleep(4); break
        n = g.menu()
        if n:
            if open(ROOT + 'cmp/run.txt').read().startswith('nat'): print('menu: memory', n, 'screen', menu_lines(), flush=True)
            chosen.append(n); g.click(300, 613); last = time.time()
        time.sleep(2)
    print('dialogue: choices offered each time', chosen, 'room now', g.room())


def hurry(g):
    """a game started with RUNAWAY_SPEED > 1: shorten the script's fixed waits and click away what is said during scenes"""
    try: speed = int(open(ROOT + 'play.speed').read())
    except (OSError, ValueError): return
    if speed < 2: return
    import threading
    nap, f = time.sleep, min(speed, 3)
    time.sleep = lambda t: nap(t if t < 1 else max(1.0, t / f))

    def skip():                       # input off = somebody talks or a scene plays: right click = next line
        while True:
            nap(0.15)
            if not g.loading and g.room() != 1000 and not g.u8(0xa85980) and not g.menu() and not g.held(): g.right(); nap(0.15)     # a stray click in the load screen picks another save
    threading.Thread(target=skip, daemon=True).start()


def main():
    cmd = sys.argv[1]
    if cmd == 'run': return run(*sys.argv[2:])
    if cmd == 'stop': return kill()
    if cmd == 'shot': return shot(sys.argv[2])
    try: open(ROOT + 'play.alive', 'w').close()                  # tells the watchdog somebody is still driving
    except OSError: pass
    import threading

    def beat():                                                  # while a command runs somebody IS driving (the watchdog's hard limit still holds)
        while True: alive(); time.sleep(10)
    threading.Thread(target=beat, daemon=True).start()
    g = Game()
    if cmd == 'do': hurry(g)
    if cmd == 'state': return g.state()
    if cmd == 'labels': return labels(g, sys.argv[2])
    text = sys.argv[2]
    if text.startswith('@'):                     # @FILE [MARK]: commands from a file, optionally from after "mark MARK" on
        lines = [l.split('#')[0].strip() for l in open(text[1:], encoding='utf-8')]
        if len(sys.argv) > 3: lines = lines[lines.index('mark ' + sys.argv[3]) + 1:]
        text = ';'.join(lines)
    took, was_cmd = time.time(), None
    for part in text.split(';'):
        if os.environ.get('PLAY_TIMING') and was_cmd: print('took %5.1f s  %s' % (time.time() - took, was_cmd), flush=True)
        took, was_cmd = time.time(), part.strip()
        try: os.utime(ROOT + 'play.alive')
        except OSError: pass
        a = part.split()
        if not a: continue
        k, v = a[0], [int(x) for x in a[1:]] if a[0] not in ('sleep', 'shot', 'mark') else a[1:]
        if k == 'click': g.click(*v)
        elif k == 'dclick': g.click(v[0], v[1], True)
        elif k == 'right': g.right()
        elif k == 'move': g.move(*v)
        elif k == 'key': g.post(0x100, v[0]); g.post(0x101, v[0])
        elif k == 'char': g.journal('char', code=v[0]); g.post(0x102, v[0])
        elif k == 'sleep': time.sleep(float(v[0]))
        elif k == 'idle': g.idle()
        elif k == 'load':                      # from the title screen: save number, 12 per screen, scrolled to the end
            g.loading = True; s = time.time()
            while g.room() != 1000 and time.time() - s < 60: time.sleep(0.1)
            time.sleep(4); g.post(0x102, 27); time.sleep(4); g.click(189, 347); time.sleep(3)
            saves = [int(x[-3:]) for x in os.listdir(os.path.join(GAME, 'SAVEGAME')) if x[-3:].isdigit()]
            first = max(0, (max(saves) + 2) // 3 - 4) * 3 + 1
            while v[0] < first: g.click(354, 372); time.sleep(2); first -= 3     # the arrow above the grid: one row up
            n = v[0] - first
            g.click((477, 688, 899)[n % 3], 165 + 145 * (n // 3)); time.sleep(5); g.loading = False
        elif k == 'wait':                      # wait until a scene is over: input back and nobody speaking for 6 s
            s = since = time.time()
            while time.time() - s < 500:
                alive()
                if g.menu(): break
                if not g.u8(0xa85980) or g.u8(0x6d62d0): since = time.time()
                if time.time() - since > 6: break
                time.sleep(0.25)
        elif k == 'rushpill':                  # hangar window while Lula keeps Rocco busy: about ten seconds to put the pill (9) in the beer (12)
            s = time.time()
            while time.time() - s < 400 and not (g.room() == 5101 and g.u8(0x9d4784) == 1 and g.u8(0xa85980) and g.point_of(12)): time.sleep(0.05)
            g.move(362, 300); time.sleep(0.2); g.move(362, 40); time.sleep(0.9)
            g.post(0x201, 1, 362, 40); time.sleep(0.1); g.post(0x202, 0, 362, 40); time.sleep(1.2)
            p = g.slot(9); g.move(*p); time.sleep(0.3); g.post(0x201, 1, *p); time.sleep(0.1); g.post(0x202, 0, *p); time.sleep(0.8)
            g.move(512, 650); time.sleep(0.5); g.move(900, 730); time.sleep(1.2)
            p = g.point_of(12)
            if not p: print('beer not there'); break
            g.move(*p); time.sleep(0.15); g.post(0x201, 1, *p); time.sleep(0.1); g.post(0x202, 0, *p); time.sleep(3)
        elif k == 'drop':                      # put down what is in hand (a right click may only cut a line short: insist)
            for _ in range(5):
                if not g.held(): break
                g.idle(); g.right(); time.sleep(3)
        elif k == 'save':                      # a new save slot through the Escape menu (no skip clicks meanwhile)
            g.loading = True; g.post(0x102, 27); time.sleep(4); g.click(189, 389); time.sleep(5); g.post(0x102, 13); time.sleep(3); g.click(186, 473); time.sleep(4); g.loading = False; g.idle()
        elif k == 'closebag': g.close_bag()
        elif k == 'lookitem':                  # open the bag, look at an item, leave the bag
            g.click(362, 40); time.sleep(2.5)
            p = g.slot(v[0]); g.move(*p); time.sleep(0.8)
            for _ in range(6):
                if g.cursor() == 1: break
                g.right(); g.move(*p); time.sleep(0.3)
            print('cursor on item', g.cursor())
            g.click(*p); time.sleep(8)
            g.click(362, 40); time.sleep(2)
        elif k == 'talk': talk(g)
        elif k == 'mark': mark(g, v[0]); print('mark', v[0], 'room', g.room(), flush=True)
        elif k == 'menu': print('menu lines', g.menu(), 'on screen', menu_lines())
        elif k == 'use':                       # item on a scene object: use ID CODE
            g.see(v[1])
            if not g.take(v[0]): break
            g.idle()
            if not g.point_of(v[1]):           # taking it made the hero walk away: go back and take it again
                g.see(v[1])
                if not g.take(v[0]): break
            g.close_bag()
            if not g.act(v[1], 0): break
        elif k == 'combine':                   # item on item: combine HELD TARGET
            if not g.take(v[0]): break
            g.click(*g.slot(v[1])); time.sleep(3)
        elif k == 'take':                      # take ITEM from the bag and keep it in hand (closes the bag)
            if not g.take(v[0]): break
            g.close_bag()
        elif k == 'quick':                     # quick CODE: click the object the instant it shows up (it is only there for a moment)
            s = time.time(); p = None
            while not p and time.time() - s < 300: p = g.point_of(v[0]); time.sleep(0.05)
            if not p: print('object %d never showed up' % v[0]); break
            g.move(*p); time.sleep(0.15); g.post(0x201, 1, *p); time.sleep(0.1); g.post(0x202, 0, *p)
        elif k in ('act', 'dact'):
            if not g.act(v[0], v[1], k == 'dact'): break
        elif k == 'fillcan':                   # at Saturne's fountain: the click sometimes misses, try again until the oil can is full
            for _ in range(4):
                if g.u8(0x8fea20) == 1: break
                g.act(10, 2); time.sleep(25); g.idle(); time.sleep(8)
                if not g.fountain(23): break
            if g.u8(0x8fea20) != 1: print('the oil can is not full'); break
        elif k == 'dial':                      # dial TARGET BUTTON_X STEP: turn the safe wheel (340 counts up, 696 down) until it shows TARGET
            target, x, step = v; stall = 0
            g.move(x, 460); time.sleep(2)
            while g.room() == 6391 and g.u8(0xa0db6c) != target and stall < 4:
                was = g.u8(0xa0db6c)
                for _ in range(min(8, ((target - was) * step) % 100)): g.click(x, 460); time.sleep(0.8)
                stall = stall + 1 if g.u8(0xa0db6c) == was else 0
            print('dial', g.u8(0xa0db6c), 'stage', g.u8(0xa0dba0)); time.sleep(6)
        elif k == 'need':                      # stop the run when an expected item is not carried: later steps would only wander
            if v[0] not in g.inventory(): print('missing item', v[0], 'in room', g.room()); break
        elif k == 'go':                        # go CODE: take an exit, again until the room changes (clicks right after an entrance are lost)
            was = g.room()
            for _ in range(4):
                if not g.act(v[0], 4): break
                s = time.time()
                while g.room() == was and time.time() - s < 60: alive(); time.sleep(0.5)
                if g.room() != was: break
                if g.held(): g.right()
            if g.room() == was: print('exit', v[0], 'of room', was, 'does not lead anywhere'); break
            time.sleep(4); g.idle()
        elif k == 'get':                       # get CODE ITEM: pick an object up, again until the item is carried
            for _ in range(4):
                if v[1] in g.inventory(): break
                if not g.act(v[0], 2): break
                s = time.time()
                while v[1] not in g.inventory() and time.time() - s < 30: alive(); time.sleep(0.5)
                time.sleep(3); g.idle()
            if v[1] not in g.inventory(): print('missing item', v[1], 'in room', g.room()); break
        elif k == 'mix':                       # mix HELD TARGET: combine two items of the bag, then leave the bag
            if not g.take(v[0]): break
            g.click(*g.slot(v[1])); time.sleep(10)
            if g.held(): g.right(); time.sleep(2)
            g.shut_bag(); g.idle()
        elif k == 'gone':                      # gone ITEM: stop here if the item is still carried (the step before it failed)
            if v[0] in g.inventory(): print('still carried:', v[0], g.item_name(v[0])); break
        elif k == 'fill':                      # fill ITEM: at the fountain until its name changes
            was = g.item_name(v[0])
            for _ in range(3):
                if g.item_name(v[0]) != was: break
                g.act(10, 2); time.sleep(25); g.idle(); time.sleep(8)
                if not g.fountain(v[0]): break
            if g.item_name(v[0]) == was: print('not filled:', was); break
        elif k == 'fountain':
            if not g.fountain(v[0]): break
        elif k == 'pick':                      # pick N: wait for the dialogue menu, choose line N (nothing when no menu comes)
            s = since = time.time()
            while time.time() - s < 300 and not g.menu():
                if not g.u8(0xa85980) or g.u8(0x6d62d0): since = time.time()
                if time.time() - since > 12: break
                time.sleep(0.25)
            if g.menu(): time.sleep(1); g.click(200, 613 + 28 * ((v[0] or g.menu()) - 1)); time.sleep(3)     # 0: the last line (goodbye)
            else: print('pick', v[0], ': no menu')
        elif k == 'room':
            s = time.time()
            while g.room() != v[0] and time.time() - s < 60: time.sleep(0.1)
            print('room', g.room())
        elif k == 'state': g.state()
        elif k == 'shot': shot(v[0])
        else: print('unknown command', k); break
    print('now: room %d hero %s cursor %d held %d' % (g.room(), g.hero(), g.cursor(), g.held()))


main()
