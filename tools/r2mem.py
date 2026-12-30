"""Read dwords of the running Runaway 2 process: r2mem.py ADDR [ADDR ...] (hex)"""
import os as _os; _REPO = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))).replace(chr(92), '/')
import ctypes, sys
k32 = ctypes.windll.kernel32
pid = int(open((_REPO + '/build/r2play/pid.txt')).read())
h = k32.OpenProcess(0x0010, False, pid)
for a in sys.argv[1:]:
    b = ctypes.create_string_buffer(4); n = ctypes.c_size_t()
    ok = k32.ReadProcessMemory(h, ctypes.c_void_p(int(a, 16)), b, 4, ctypes.byref(n))
    print(a, '%08x' % int.from_bytes(b.raw, 'little') if ok else 'ERR')
