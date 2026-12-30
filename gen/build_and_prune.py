"""Regenerate scenes_gen.inc and handlers_gen.inc, build build/runaway_sdl.exe, and move functions that fail to
compile into build/state_exclude.txt / build/handler_exclude.txt (they are then simply not used). Loops until clean.
Usage (from anywhere): python -I gen/build_and_prune.py"""
import os, re, subprocess, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace(chr(92), '/')
BUILD = ROOT + '/build'; GEN = ROOT + '/gen'
os.chdir(BUILD)
SDL = os.environ.get('RUNAWAY_SDL', ROOT + '/runtime/SDL2-2.32.10')
BAT = os.environ.get('RUNAWAY_VCVARS32', r'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat')
BUILD_WIN = BUILD.replace('/', chr(92)); SRC_WIN = (ROOT + '/src').replace('/', chr(92))
CMD = ('cmd /c ""%s" >nul 2>&1 && cd /d "%s" && cl /nologo /w /TC /errorReport:none /I"%s" /I. '
       '"%s\\game_test.c" "%s\\shim_io.c" "%s\\osdep_win32.c" "%s\\frontend_sdl.c" "%s\\sprites.c" "%s\\hero.c" "%s\\gamethread.c" '
       '/I"%s\\include" /Fe:runaway_sdl.exe /link /MAP:runaway.map /BASE:0x400000 /FIXED /DYNAMICBASE:NO '
       '/LIBPATH:"%s\\lib\\x86" SDL2.lib shell32.lib legacy_stdio_definitions.lib > build7.log 2>&1"') % (
       BAT, BUILD_WIN, SRC_WIN, SRC_WIN, SRC_WIN, SRC_WIN, SRC_WIN, SRC_WIN, SRC_WIN, SRC_WIN, SDL, SDL)

def load(p): return set(open(p).read().split()) if os.path.exists(p) else set()
for it in range(12):
    subprocess.run([sys.executable, '-I', GEN + '/gen_scenes2.py'], check=True, capture_output=True)
    subprocess.run([sys.executable, '-I', GEN + '/gen_handlers.py'], check=True, capture_output=True)
    if os.path.exists('runaway_sdl.exe'):
        try: os.remove('runaway_sdl.exe')
        except OSError: pass
    subprocess.run(CMD, shell=True)
    log = open('build7.log', encoding='cp850', errors='replace').read()
    errs = re.findall(r'(\w+_gen\.inc)\((\d+)\) *: (?:fatal )?error', log)
    other = [l for l in log.split('\n') if 'error' in l and '_gen.inc' not in l]
    if not errs and not other and os.path.exists('runaway_sdl.exe'):
        print('BUILD CLEAN after', it + 1, 'iteration(s); excluded: state', len(load('state_exclude.txt')), 'handlers', len(load('handler_exclude.txt'))); break
    if other: print('non-generated-code errors:', other[:4]); break
    bad = {'scenes_gen.inc': set(), 'handlers_gen.inc': set()}
    for fname, ln in errs:
        lines = open(fname, encoding='latin1').read().split('\n')
        fn = None
        for i, l in enumerate(lines[:int(ln)]):
            m = re.match(r'^int (FUN_[0-9a-f]{8})\(', l)
            if m: fn = m.group(1)
        if fn: bad[fname].add(fn)
    print('iteration', it + 1, {k: len(v) for k, v in bad.items()})
    new_s = bad['scenes_gen.inc'] - load('state_exclude.txt'); new_h = bad['handlers_gen.inc'] - load('handler_exclude.txt')
    if not new_s and not new_h: print('nothing new to exclude; stopping', sorted(bad['scenes_gen.inc'] | bad['handlers_gen.inc'])[:6]); break
    if new_s: _t = chr(10).join(sorted(load('state_exclude.txt') | new_s)); open('state_exclude.txt', 'w').write(_t)      # (compute first: open(..., 'w') truncates the file)
    if new_h: _t = chr(10).join(sorted(load('handler_exclude.txt') | new_h)); open('handler_exclude.txt', 'w').write(_t)
