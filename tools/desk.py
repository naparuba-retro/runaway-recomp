"""desk.py SCRIPT [args...]: run a Python test driver on a separate, never shown Windows desktop. Nothing it starts (the games) can reach the user's screen,
mouse or keyboard focus. The driver enumerates and posts messages to the windows of that desktop as usual; it must write its own log (no console).
Sound is not tied to a desktop: the driver mutes the game itself. No crash dialogs."""
import ctypes, ctypes.wintypes as W, subprocess, sys

k = ctypes.windll.kernel32; u = ctypes.windll.user32
u.CreateDesktopW.restype = W.HANDLE


class SI(ctypes.Structure):
    _fields_ = [('cb', W.DWORD), ('r', W.LPWSTR), ('desktop', W.LPWSTR), ('title', W.LPWSTR)] + [(n, W.DWORD) for n in 'x y xs ys xc yc fill flags'.split()] \
        + [('show', W.WORD), ('cb2', W.WORD), ('p', ctypes.c_void_p), ('i', W.HANDLE), ('o', W.HANDLE), ('e', W.HANDLE)]


class PI(ctypes.Structure):
    _fields_ = [('process', W.HANDLE), ('thread', W.HANDLE), ('pid', W.DWORD), ('tid', W.DWORD)]


assert u.CreateDesktopW('runaway_test', None, None, 0, 0x10000000, None), 'no desktop'
k.SetErrorMode(0x8003)      # inherited by the children
si = SI(); si.cb = ctypes.sizeof(si); si.desktop = 'winsta0\\runaway_test'; pi = PI()
cmd = ctypes.create_unicode_buffer(subprocess.list2cmdline([sys.executable, '-I'] + sys.argv[1:]))
assert k.CreateProcessW(None, cmd, None, None, False, 0x08000000, None, None, ctypes.byref(si), ctypes.byref(pi)), ctypes.GetLastError()
k.WaitForSingleObject(pi.process, 0xffffffff)
