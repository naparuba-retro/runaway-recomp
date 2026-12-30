"""r2watch PID ADDR [LEN=2]: attach as debugger, hardware write-watch ADDR on every thread, log EIP + new value to build/r2play/watch.log
(used to find who writes a bad value; detaches on 'stop' file or after 60000 hits)."""
import os as _os; _REPO = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))).replace(chr(92), '/')
import ctypes, ctypes.wintypes as W, struct, sys, os, time
k = ctypes.windll.kernel32
pid = int(sys.argv[1]); addr = int(sys.argv[2], 16); ln = int(sys.argv[3]) if len(sys.argv) > 3 else 2
LOG = open((_REPO + '/build/r2play/watch.log'), 'w')
class CTX(ctypes.Structure):
    _fields_ = [('ContextFlags', W.DWORD)] + [(n, W.DWORD) for n in ('Dr0','Dr1','Dr2','Dr3','Dr6','Dr7')] + [('FloatSave', ctypes.c_byte*112)] + [(n, W.DWORD) for n in ('SegGs','SegFs','SegEs','SegDs','Edi','Esi','Ebx','Edx','Ecx','Eax','Ebp','Eip','SegCs','EFlags','Esp','SegSs')] + [('Ext', ctypes.c_byte*512)]
class TE(ctypes.Structure): _fields_ = [('sz',W.DWORD),('u',W.DWORD),('tid',W.DWORD),('pid',W.DWORD),('b',W.LONG),('d',W.LONG),('f',W.DWORD)]
def tids():
    s = k.CreateToolhelp32Snapshot(4, 0); te = TE(); te.sz = ctypes.sizeof(te); r = []
    ok = k.Thread32First(s, ctypes.byref(te))
    while ok:
        if te.pid == pid: r.append(te.tid)
        ok = k.Thread32Next(s, ctypes.byref(te))
    k.CloseHandle(s); return r
def setdr(tid, on):
    h = k.OpenThread(0x1F03FF, False, tid)
    if not h: return
    c = CTX(); c.ContextFlags = 0x10010
    if k.Wow64GetThreadContext(h, ctypes.byref(c)):
        lenbits = {1: 0, 2: 1, 4: 3}[ln]
        c.Dr0 = addr if on else 0; c.Dr7 = (1 | (1 << 16) | (lenbits << 18)) if on else 0; c.Dr6 = 0
        k.Wow64SetThreadContext(h, ctypes.byref(c))
    k.CloseHandle(h)
hp = k.OpenProcess(0x1F0FFF, False, pid)
def val():
    b = ctypes.create_string_buffer(4); n = ctypes.c_size_t(); k.ReadProcessMemory(hp, addr, b, ln, ctypes.byref(n)); return int.from_bytes(b.raw[:ln], 'little', signed=True)
def stack(h, esp):
    b = ctypes.create_string_buffer(0x80); n = ctypes.c_size_t(); k.ReadProcessMemory(hp, esp, b, 0x80, ctypes.byref(n))
    v = struct.unpack('<32I', b.raw); return [hex(x) for x in v if 0x401000 <= x < 0x600000 or 0x20000000 <= x < 0x20100000][:6]
if not k.DebugActiveProcess(pid): sys.exit('attach failed')
k.DebugSetProcessKillOnExit(False)
class EV(ctypes.Structure): _fields_ = [('code',W.DWORD),('pid',W.DWORD),('tid',W.DWORD),('pad',W.DWORD),('u',ctypes.c_byte*160)]
ev = EV(); hits = 0; armed = False; LOG.write("attached\n"); LOG.flush()
while True:
    if not k.WaitForDebugEvent(ctypes.byref(ev), 1000):
        if os.path.exists((_REPO + '/build/r2play/watch.stop')): break
        continue
    cont = 0x10002
    if ev.code == 2 or ev.code == 1 or ev.code == 3:   # create thread/process
        pass
    if ev.code == 1:  # EXCEPTION_DEBUG_EVENT
        exc = struct.unpack_from('<I', bytes(ev.u), 0)[0]
        if exc in (0x80000004, 0x4000001E):      # single step / wow64 single step = our watchpoint
            h = k.OpenThread(0x1F03FF, False, ev.tid); c = CTX(); c.ContextFlags = 0x10007
            k.Wow64GetThreadContext(h, ctypes.byref(c)); k.CloseHandle(h)
            hits += 1
            LOG.write('tid %d eip %x val %d  stack %s\n' % (ev.tid, c.Eip, val(), stack(h, c.Esp))); LOG.flush()
        elif exc in (0x80000003, 0x4000001F):
            if not armed:
                for t in tids(): setdr(t, True)
                armed = True; LOG.write('armed\n'); LOG.flush()
        else:
            cont = 0x80010001
    if ev.code == 6: pass
    k.ContinueDebugEvent(ev.pid, ev.tid, cont)
    if hits > 60000: break
for t in tids(): setdr(t, False)
k.DebugActiveProcessStop(pid); LOG.write('detached\n'); LOG.close()
