"""Builds Runaway 2 from the translated code: build/runaway2_native.exe (loader) + build/native_game.dll.  python -I lift/build.py"""
import concurrent.futures as cf, glob, os, subprocess, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace('\\', '/')
BUILD = os.environ.get('RUNAWAY_BUILD', ROOT + '/build').replace('\\', '/'); L = BUILD + '/lift'      # RUNAWAY_BUILD: where the app wants the result
os.makedirs(L, exist_ok=True)
GAME = os.environ.get('RUNAWAY_GAME', 'C:/Games/Runaway 2 - The Dream of the Turtle')
BAT = os.environ.get('RUNAWAY_VCVARS32', ROOT + '/runtime/msvc/env_x86.bat')
subprocess.run([sys.executable, '-I', ROOT + '/lift/translate.py', GAME + '/Runaway2.exe', L], check=True)
W = lambda p: p.replace('/', '\\')
def run(cmd, log):
    full = 'cmd /c ""%s" >nul 2>&1 && cd /d "%s" && %s > "%s" 2>&1"' % (W(BAT), W(L), cmd, log)
    r = subprocess.run(full, shell=True)
    return r.returncode, open(L + '/' + log, encoding='cp850', errors='replace').read()
inc = '/I"%s" /I"%s" /I"%s"' % (W(ROOT + '/lift'), W(L), W(ROOT + '/native'))
srcs = sorted(glob.glob(L + '/part*.c')) + [L + '/table.c', ROOT + '/lift/runtime.c', ROOT + '/lift/touch.c', ROOT + '/carnet/carnet.c']
def one(src):
    n = os.path.splitext(os.path.basename(src))[0]
    opt = '/O1' if n.startswith('part') or n == 'table' else '/Od'
    return n, run('cl /nologo /c /w /MT /arch:SSE2 /GS- %s %s /errorReport:none "%s" /Fo%s.obj' % (opt, inc, W(src), n), n + '.log')
with cf.ThreadPoolExecutor(os.cpu_count()) as ex:
    res = list(ex.map(one, srcs))
failed = [(n, r[1]) for n, r in res if r[0]]
for n, log in failed[:3]:
    print(n, '\n'.join([l for l in log.split('\n') if 'error' in l][:8]))
if failed: sys.exit('compile failed')
objs = ' '.join(os.path.splitext(os.path.basename(s))[0] + '.obj' for s in srcs)
rc, log = run('link /nologo /DLL /BASE:0x20000000 /DYNAMICBASE:NO /OUT:..\\native_game.dll /MAP:..\\native_game.map %s kernel32.lib user32.lib ole32.lib uuid.lib' % objs, 'link.log')
if rc: sys.exit(log[:2000])
BOOT = '/DEXE_NAME=\\"Runaway2.exe\\" /DORIG_SIZE=0x1280000'
rc, log = run('cl /nologo /w /O1 /TC /GS- %s /errorReport:none "%s" /Fe:..\\runaway2_native.exe /link /NODEFAULTLIB /ENTRY:boot /SUBSYSTEM:WINDOWS kernel32.lib /BASE:0x400000 /FIXED /DYNAMICBASE:NO /OPT:NOREF /NXCOMPAT /STACK:0x800000' % (BOOT, W(ROOT + '/native/native_boot.c')), 'boot.log')
if rc: sys.exit(log[:2000])
print('built')
