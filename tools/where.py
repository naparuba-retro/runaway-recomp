"""Where is the running native game?  Prints each thread's position, the x87 state and the last functions entered (build/native_game.map gives names).
Usage: python -I tools/where.py [COUNT]   (the game started by tools/play.py)"""
import os as _os; _REPO = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))).replace(chr(92), '/')
import bisect, ctypes, ctypes.wintypes as W, re, struct, sys

ROOT = (_REPO + '/build/')
k32 = ctypes.windll.kernel32
pid = int(open(ROOT + 'play.pid').read())
h = k32.OpenProcess(0x0010 | 0x0400, False, pid)
syms = []
for line in open(ROOT + 'native_game.map', errors='replace'):
    m = re.match(r'\s+[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})', line)
    if m: syms.append((int(m.group(2), 16), m.group(1)))
syms.sort()
addrs = [a for a, _ in syms]
named = {n: a for a, n in syms}


def name(a):
    if 0x20000000 <= a < 0x20400000:
        i = bisect.bisect_right(addrs, a) - 1
        return '%s+%x' % (syms[i][1], a - syms[i][0])
    return '%08x' % a


def rd(a, n):
    buf = ctypes.create_string_buffer(n); got = ctypes.c_size_t()
    return buf.raw if k32.ReadProcessMemory(h, ctypes.c_void_p(a), buf, n, ctypes.byref(got)) else bytes(n)


class TE(ctypes.Structure):
    _fields_ = [('size', W.DWORD), ('usage', W.DWORD), ('tid', W.DWORD), ('pid', W.DWORD), ('pri', W.LONG), ('dpri', W.LONG), ('flags', W.DWORD)]


snap = k32.CreateToolhelp32Snapshot(4, 0)
te = TE(); te.size = ctypes.sizeof(te)
tids = []
ok = k32.Thread32First(snap, ctypes.byref(te))
while ok:
    if te.pid == pid: tids.append(te.tid)
    ok = k32.Thread32Next(snap, ctypes.byref(te))
for tid in tids:
    th = k32.OpenThread(0x1FFFFF, False, tid)
    if not th: continue
    ctx = (ctypes.c_ubyte * 716)()
    struct.pack_into('<I', ctx, 0, 0x1000B)
    k32.Wow64SuspendThread(th)
    got = k32.Wow64GetThreadContext(th, ctx)
    c = bytes(ctx)
    esp = struct.unpack_from('<I', c, 0xC4)[0]
    stack = rd(esp, 4096)
    k32.ResumeThread(th)
    if not got: continue
    eip = struct.unpack_from('<I', c, 0xB8)[0]
    found = [v for v in struct.unpack('<%dI' % (len(stack) // 4), stack) if 0x20001000 <= v < 0x20320000 or 0x402000 <= v < 0x5b0000]
    if not found and not 0x20000000 <= eip < 0x20400000: continue
    print('thread %d eip %s  x87 cw=%04x sw=%04x tags=%04x' % (tid, name(eip), *(struct.unpack_from('<I', c, o)[0] & 0xffff for o in (28, 32, 36))))
    r = {n: struct.unpack_from('<I', c, o)[0] for n, o in (('eax', 0xB0), ('ecx', 0xAC), ('edx', 0xA8), ('ebp', 0xB4))}
    if 0x20000000 <= eip < 0x20400000:
        print('    regs', ' '.join('%s=%08x' % kv for kv in r.items()), ' locals ebp-0x28..:', ' '.join('%08x' % v for v in struct.unpack('<10I', rd(r['ebp'] - 0x28, 40))))
    for v in found[:12]: print('    stack', name(v))
# the ring of the last functions entered (_penter)
if '_trace_ring' in named:
    pos = struct.unpack('<I', rd(named['_trace_pos'], 4))[0]
    ring = struct.unpack('<8192I', rd(named['_trace_ring'], 32768))
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 40
    last = [name(ring[(pos - 1 - k) & 8191]).split('+')[0] for k in range(n)]
    print('last entered (newest first):', ' '.join(last))
