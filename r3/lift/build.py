"""Builds Runaway 3 from the translated code: build/runaway3_native.exe (loader) + build/native_game.dll.  python -I lift/build.py"""
import concurrent.futures as cf, glob, os, subprocess, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace('\\', '/')
BUILD = os.environ.get('RUNAWAY_BUILD', ROOT + '/build').replace('\\', '/'); L = BUILD + '/lift'
os.makedirs(L, exist_ok=True)
GAME = os.environ.get('RUNAWAY_GAME', 'C:/Games/Runaway 3 - A Twist Of Fate')
BAT = os.environ.get('RUNAWAY_VCVARS32', ROOT + '/../runtime/msvc/env_x86.bat')
subprocess.run([sys.executable, '-I', ROOT + '/lift/translate.py', GAME + '/RATOF.exe', L], check=True)
# share the machine: few workers, below-normal priority (inherited by the compilers), temporary files of our own
os.environ['TMP'] = os.environ['TEMP'] = (BUILD + '/tmp').replace('/', '\\'); os.makedirs(BUILD + '/tmp', exist_ok=True)
import ctypes; k = ctypes.windll.kernel32; k.GetCurrentProcess.restype = ctypes.c_void_p; k.SetPriorityClass(ctypes.c_void_p(k.GetCurrentProcess()), 0x4000)
W = lambda p: p.replace('/', '\\')
def run(cmd, log):
    full = 'cmd /c ""%s" >nul 2>&1 && cd /d "%s" && %s > "%s" 2>&1"' % (W(BAT), W(L), cmd, log)
    r = subprocess.run(full, shell=True)
    return r.returncode, open(L + '/' + log, encoding='cp850', errors='replace').read()
inc = '/I"%s" /I"%s" /I"%s"' % (W(ROOT + '/lift'), W(L), W(ROOT + '/native'))
srcs = sorted(glob.glob(L + '/part*.c')) + [L + '/table.c', ROOT + '/lift/runtime.c', ROOT + '/lift/safe.c', ROOT + '/lift/eh.c', ROOT + '/../carnet/carnet.c']
def one(src):
    n = os.path.splitext(os.path.basename(src))[0]
    opt = '/O1' if n.startswith('part') or n == 'table' else '/Od'
    return n, run('cl /nologo /c /w /MT /arch:SSE2 /GS- %s %s /errorReport:none "%s" /Fo%s.obj' % (opt, inc, W(src), n), n + '.log')
with cf.ThreadPoolExecutor(4) as ex:
    res = list(ex.map(one, srcs))
failed = [(n, r[1]) for n, r in res if r[0]]
for n, log in failed[:3]:
    print(n, '\n'.join([l for l in log.split('\n') if 'error' in l][:8]))
if failed: sys.exit('compile failed')
objs = ' '.join(os.path.splitext(os.path.basename(s))[0] + '.obj' for s in srcs)
rc, log = run('link /nologo /DLL /BASE:0x20000000 /DYNAMICBASE:NO /OUT:..\\native_game.dll /MAP:..\\native_game.map %s kernel32.lib user32.lib ole32.lib uuid.lib gdi32.lib' % objs, 'link.log')
if rc: sys.exit(log[:2000])
BOOT = '/DEXE_NAME=\\"RATOF.exe\\" /DORIG_SIZE=0x1420000'
rc, log = run('cl /nologo /w /O1 /TC /GS- %s /errorReport:none "%s" /Fe:..\\runaway3_native.exe /link /NODEFAULTLIB /ENTRY:boot /SUBSYSTEM:WINDOWS kernel32.lib /BASE:0x400000 /FIXED /DYNAMICBASE:NO /OPT:NOREF /NXCOMPAT /STACK:0x800000' % (BOOT, W(ROOT + '/native/native_boot.c')), 'boot.log')
if rc: sys.exit(log[:2000])
# Direct3D's helper library is not part of a fresh Windows: it lives beside the loader (the app provides it, RUNAWAY_D3DX9; else this machine's)
import shutil
if not os.path.exists(BUILD + '/d3dx9_35.dll'):
    shutil.copy(os.environ.get('RUNAWAY_D3DX9') or os.environ['SystemRoot'] + '/SysWOW64/d3dx9_35.dll', BUILD + '/d3dx9_35.dll')
print('built')
