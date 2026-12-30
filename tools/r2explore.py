"""Unattended explorer for Runaway 2 on the native port: exercise every meaningful interaction, look for crashes and hangs.

  python -I tools/r2explore.py MINUTES CHAPTER [CHAPTER...]

Per chapter (new game + chapter cheat) it reads the game's own action tables and tries, on the current screen, every
verb and every held item whose action is not the "nothing" one, answers dialogues, then takes exits. It leaves a
chapter when nothing new has happened for a while. Crashes and hangs are copied to build/r2play/explore/ with the
last actions; the culprit action is not tried again. Executed translated functions accumulate in cov.bin."""
import os as _os; _REPO = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))).replace(chr(92), '/')
import ctypes, ctypes.wintypes as W, json, os, shutil, struct, subprocess, sys, time, collections
from PIL import ImageGrab

ROOT = (_REPO + '/')
OUT = ROOT + 'build/r2play/'
EX = OUT + 'explore/'
GAME = 'C:/Games/Runaway 2 - The Dream of the Turtle'
os.makedirs(EX, exist_ok=True)
open(OUT + 'pid.txt', 'a').close()
if not open(OUT + 'pid.txt').read().strip(): open(OUT + 'pid.txt', 'w').write('0')
src = open(ROOT + 'tools/r2act.py').read().split("if __name__")[0]
exec(src)                                    # rd, wr, u8, u16, s16, u32, screen, name, point, drop
user32 = ctypes.windll.user32; user32.SetProcessDPIAware()
SCENE = {1: 1000, 2: 3000, 3: 7000, 4: 2000, 5: 4000, 6: 5000}
TITLE = {1: (520, 255), 2: (765, 205), 3: (360, 380), 4: (730, 370), 5: (230, 545), 6: (510, 550)}    # title screen photos
CTLPY = [sys.executable, '-I', ROOT + 'tools/r2ctl.py']


class Dead(Exception): pass


def log(*a):
    line = time.strftime('%H:%M:%S ') + ' '.join(str(x) for x in a)
    print(line, flush=True)
    open(EX + 'explore.log', 'a', encoding='utf-8').write(line + '\n')


def ctl(*a):
    return subprocess.run(CTLPY + [str(x) for x in a], capture_output=True, text=True, timeout=90)


def alive():
    code = W.DWORD()
    return bool(k32.GetExitCodeProcess(h, ctypes.byref(code))) and code.value == 259


def hwnd():
    pid = int(open(OUT + 'pid.txt').read()) if os.path.exists(OUT + 'pid.txt') else 0
    found = []
    cb = ctypes.WINFUNCTYPE(ctypes.c_bool, W.HWND, W.LPARAM)

    def each(w, _):
        q = W.DWORD(); user32.GetWindowThreadProcessId(w, ctypes.byref(q))
        if q.value == pid and user32.IsWindowVisible(w):
            r = W.RECT(); user32.GetWindowRect(w, ctypes.byref(r)); found.append(((r.right - r.left) * (r.bottom - r.top), w))
        return True
    user32.EnumWindows(cb(each), 0)
    return max(found)[1] if found else 0


def origin():
    w = hwnd()
    if not w: raise Dead('no window')
    r = W.RECT(); user32.GetWindowRect(w, ctypes.byref(r)); return w, r.left, r.top


def move(x, y):
    w, l, t = origin()
    user32.SetCursorPos(l + x + 1, t + y); user32.SetCursorPos(l + x, t + y)


def click(x, y, right=False):
    w, l, t = origin(); user32.SetForegroundWindow(w); move(x, y); time.sleep(0.25)
    d, up = (0x08, 0x10) if right else (0x02, 0x04)
    user32.mouse_event(d, 0, 0, 0, 0); time.sleep(0.25); user32.mouse_event(up, 0, 0, 0, 0)


def shot(path):
    w, l, t = origin(); ImageGrab.grab((l, t, l + 1024, t + 768)).save(path)


def choices():
    """number of answer rows: the scene stops at y 600 then, and each row starts with a small arrow at the left"""
    w, l, t = origin()
    im = ImageGrab.grab((l, t + 600, l + 1024, t + 768)).convert('L')
    if im.crop((0, 1, 1024, 4)).getextrema()[1] > 12: return 0      # the scene is still drawn down there
    n = 0
    while n < 6 and 20 + 28 * n <= 168:
        box = im.crop((1, 7 + 28 * n, 12, 20 + 28 * n))
        if box.getextrema()[1] <= 120: break
        n += 1
    return n


def state():
    return (u16(0xfdb7b6), u8(0x60945c), u32(0x16076d4), u8(0xfdb7d8), inventory())


def inventory():
    return tuple(rd(0x12b3140, u8(0x154af72) + 1)[1:])


def coverage():
    try:
        base, n = COV
        cur = rd(base, n)
    except BaseException:
        return
    old = open(EX + 'cov.bin', 'rb').read() if os.path.exists(EX + 'cov.bin') else b''
    if len(old) != n: old = bytes(n)
    new = bytes(a | b for a, b in zip(old, cur))
    open(EX + 'cov.bin', 'wb').write(new)
    return sum(new)


def settle(limit=240):
    """wait until the player has the control back (0x160ff80: the cursor is drawn) or answers are offered,
    clicking through the lines of cutscenes meanwhile"""
    t0 = time.time(); calm = 0; last = None
    while time.time() - t0 < limit:
        if not alive(): raise Dead('process ended')
        n = choices()
        free = u8(0x160ff80) != 0 and not u32(0x16076d4)
        sig = (u16(0xfdb7b6), u16(0x12448d4), n, free)
        calm = calm + 1 if (n or free) and sig == last else 0
        last = sig
        if calm >= (2 if n else 4): return n
        if not n and not free and u8(0xfdb7d8) == 0 and time.time() - t0 > 3: click(1012, 100)
        time.sleep(0.7)
    return -1


def start(chapter):
    global h, COV
    ctl('stop'); time.sleep(3)
    for f in ('DDraw.dll', 'D3DImm.dll', 'dgVoodoo.conf'):
        if not os.path.exists(os.path.join(GAME, f)): shutil.copyfile(os.path.join(GAME, f + '.dgvoodoo-off'), os.path.join(GAME, f))
    for attempt in range(3):
        ctl('start'); time.sleep(3)
        h = k32.OpenProcess(0x0438, False, int(open(OUT + 'pid.txt').read()))
        time.sleep(25)
        try:
            before = u16(0xfdb7b6)
            for _ in range(3):
                ctl('click', *TITLE[chapter]); time.sleep(8)
                if u16(0xfdb7b6) != before: break
            else:
                raise Dead('the title screen did not take the click')        # never press Esc there: it quits
            for _ in range(4): ctl('key', 'esc'); time.sleep(3)
            if u8(0xfdb7d8) == 1: ctl('key', 'esc'); time.sleep(4)
            line = [l for l in open(OUT + 'game.log') if l.startswith('cov ')][0].split()
            COV = (int(line[1], 16), int(line[2]))
            settle()
            log('started chapter', chapter, 'state', state()[:2], 'inventory', inventory())
            return
        except BaseException as e:
            log('start failed', repr(e))
            keep('start')
            ctl('stop'); time.sleep(3)
    raise SystemExit('cannot start')


history = collections.deque(maxlen=30)
crashes = 0


def keep(kind):
    global crashes
    crashes += 1
    base = EX + '%s_%s_%d' % (kind, time.strftime('%H%M%S'), crashes)
    try: shutil.copyfile(OUT + 'game.log', base + '.log')
    except OSError: pass
    json.dump(list(history), open(base + '.json', 'w'))
    for line in open(base + '.log', errors='replace') if os.path.exists(base + '.log') else []:
        if line.startswith(('CRASH', 'LIFT')): log('  ', line.strip()[:400])
    log('kept', base)


def visible_codes():
    import numpy as np
    m, cm, sx, sy = screen()
    return [int(c) for c in np.unique(cm) if 0 < c < 0x1f and name(int(c)).strip()]


def candidates():
    """(kind, code, verb_or_item, action) for the current screen; action 0/1 = nothing happens"""
    out, exits = [], []
    inv = inventory()
    for c in visible_codes():
        for v in (1, 2, 3):
            a = u16(0x1571b20 + (v + c * 6) * 4)
            if a > 1: out.append(('verb', c, v, a))
        a = u16(0x1571b20 + (4 + c * 6) * 4)
        if a > 1: exits.append(('verb', c, 4, a))
        for it in inv:
            a = u16(0x144d840 + (it * 0x1f + c) * 4)
            if a > 1: out.append(('item', c, it, a))
    return out, exits


def reach(code):
    """put the cursor on a pixel of the code, scrolling if needed"""
    for _ in range(6):
        p = point(code)
        if not p:
            m, cm, sx, sy = screen()
            import numpy as np
            ys, xs = np.nonzero(cm == code)
            if len(xs) == 0: return None
            move(3 if xs.mean() < sx + 512 else 1020, 380); time.sleep(3.5); continue
        move(*p); time.sleep(0.9)
        if u8(0x131b5aa) == code: return p
    return None


def perform(cand):
    kind, code, v, action = cand
    p = reach(code)
    if not p: return False
    if kind == 'verb':
        for _ in range(5):
            if u8(0xfd8d48) == v: break
            click(*p, right=True); time.sleep(0.8)
        if u8(0xfd8d48) != v: return False
        click(*p)
    else:                                   # hold the item the way the game does: flag + its cursor number as verb
        wr(0xfd8d48, bytes([(u8(0x1607840 + v) + u8(0x154af1a)) & 0xff])); wr(0x147e1e0, bytes([v]))
        time.sleep(0.9); click(*p)
    time.sleep(2.5)
    n = settle()
    if n == 0 and u8(0x147e1e0): drop()
    return True


def explore(chapter, until, bad):
    start(chapter)
    done = set(); talk = collections.Counter(); exits_used = collections.Counter(); seen_scenes = set()
    idle = 0; answers = 0; last_cov = 0; last_report = time.time(); cand = None
    while time.time() < until:
        try:
            if not alive(): raise Dead('process ended')
            n = settle()
            if n < 0:
                log('HANG? busy for 150 s in scene', u16(0xfdb7b6), 'after', history[-1] if history else None)
                shot(EX + 'hang_%s.png' % time.strftime('%H%M%S')); ctl('key', 'esc'); time.sleep(8)
                if settle(60) < 0:
                    keep('hang')
                    if cand: bad.add((chapter,) + cand)
                    start(chapter); done.clear()
                continue
            sc, chap, busy, menu, inv = state()
            if chap != chapter and chap in SCENE:
                log('chapter', chapter, 'reached chapter', chap, '- transition works'); chapter = chap; idle = 0
            if menu:
                ctl('key', 'esc'); time.sleep(3); continue
            if sc not in seen_scenes:
                seen_scenes.add(sc); idle = 0
                shot(EX + 'ch%d_scene%d.png' % (chapter, sc))
            if n:
                key = (sc, n)
                i = talk[key] % n; talk[key] += 1; answers += 1
                if answers > 60: i = n - 1            # the last answer leaves
                history.append(('answer', sc, i, n)); log(' ', chapter, sc, 'answer', i, 'of', n)
                click(120, 613 + 28 * i); time.sleep(3)
                idle += 0 if talk[key] == 1 else 1
                if answers < 90: continue
            answers = 0
            todo, exits = candidates()
            todo = [c for c in todo if (sc,) + c not in done and (chapter,) + c not in bad]
            todo.sort(key=lambda c: (c[0] != 'verb', c[2] if c[0] == 'verb' else 0, c[1]))
            if not todo and not exits: log('  nothing here', sc, 'codes', [(c, name(c)) for c in visible_codes()], 'free', u8(0x160ff80))
            if todo:
                cand = todo[0]; done.add((sc,) + cand); idle = 0
            elif exits:
                exits = [c for c in exits if (chapter,) + c not in bad]
                if not exits: break
                cand = min(exits, key=lambda c: (exits_used[(sc, c[1])], c[1]))
                exits_used[(sc, cand[1])] += 1; idle += 1
            else:
                idle += 3; ctl('key', 'esc'); time.sleep(4)
                if idle > 40: break
                continue
            history.append((chapter, sc) + cand)
            before = inventory()
            ok = perform(cand)
            if not ok: log('  cannot do', sc, cand, name(cand[1]))
            else: log(' ', chapter, sc, cand, name(cand[1]))
            if inventory() != before:
                log('  inventory', before, '->', inventory()); idle = 0
            if idle > 40: break
            c = coverage()
            if c and time.time() - last_report > 300:
                log('coverage', c, '(+%d)' % (c - last_cov), 'scenes', len(seen_scenes)); last_cov = c; last_report = time.time()
        except (Dead, SystemExit, OSError) as e:
            if isinstance(e, SystemExit) and str(e) == 'cannot start': raise
            log('DIED:', repr(e), 'after', history[-1] if history else None)
            time.sleep(3); keep('crash')
            if cand: bad.add((chapter,) + cand)
            start(chapter); done.clear()
    log('leaving chapter', chapter, 'scenes', sorted(seen_scenes), 'coverage', coverage())


if __name__ == '__main__':
    end = time.time() + 60 * float(sys.argv[1])
    chapters = [int(x) for x in sys.argv[2:]]
    bad = set()
    try:
        for i, ch in enumerate(chapters):
            if time.time() >= end: break
            share = (end - time.time()) / (len(chapters) - i)
            explore(ch, time.time() + share, bad)
    finally:
        ctl('stop')
        for f in ('DDraw.dll', 'D3DImm.dll', 'dgVoodoo.conf'):
            try: os.remove(os.path.join(GAME, f))
            except OSError: pass
        log('end; crashes/hangs kept:', crashes)
