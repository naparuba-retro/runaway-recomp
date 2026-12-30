"""Un-exclude one state function and show the compile errors it produces. Usage: python -I gen/diag.py FUN_00455ae0"""
import os, re, subprocess, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace(chr(92), '/')
BUILD = ROOT + '/build'; GEN = ROOT + '/gen'
os.chdir(BUILD)
target = sys.argv[1]
ex = [e for e in open('state_exclude.txt').read().split() if e != target] if os.path.exists('state_exclude.txt') else []
open('state_exclude.txt', 'w').write(chr(10).join(ex))
subprocess.run([sys.executable, '-I', GEN + '/gen_scenes2.py'], capture_output=True)
subprocess.run([sys.executable, '-I', GEN + '/gen_handlers.py'], capture_output=True)
SDL = os.environ.get('RUNAWAY_SDL', ROOT + '/runtime/SDL2-2.32.10')
BAT = os.environ.get('RUNAWAY_VCVARS32', r'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat')
BUILD_WIN = BUILD.replace('/', chr(92)); SRC_WIN = (ROOT + '/src').replace('/', chr(92))
cmd = ('cmd /c ""%s" >nul 2>&1 && cd /d "%s" && cl /nologo /w /TC /errorReport:none /I"%s" /I. '
       '"%s\\game_test.c" "%s\\shim_io.c" "%s\\osdep_win32.c" "%s\\frontend_sdl.c" "%s\\sprites.c" "%s\\hero.c" "%s\\gamethread.c" '
       '/I"%s\\include" /Fe:diag.exe /link /BASE:0x400000 /FIXED /DYNAMICBASE:NO /LIBPATH:"%s\\lib\\x86" '
       'SDL2.lib shell32.lib legacy_stdio_definitions.lib > diag.log 2>&1"') % (
       BAT, BUILD_WIN, SRC_WIN, SRC_WIN, SRC_WIN, SRC_WIN, SRC_WIN, SRC_WIN, SRC_WIN, SRC_WIN, SDL, SDL)
subprocess.run(cmd, shell=True)
log = open('diag.log', encoding='cp850', errors='replace').read().split(chr(10))
for l in log:
    m = re.search(r'(\w+_gen\.inc)\((\d+)\) *: (?:fatal )?error (C\d+)', l)
    if m:
        lines = open(m.group(1), encoding='latin1').read().split(chr(10))
        print(m.group(3), m.group(1), m.group(2), lines[int(m.group(2)) - 1].strip()[:120])
