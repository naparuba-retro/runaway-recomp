"""Assembles build/essai-deck/ (python -I tools/deck/make.py, after the port is built)"""
import os, shutil, subprocess, glob
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRC, OUT, OBJ = ROOT + '/tools/deck/', ROOT + '/build/essai-deck/', ROOT + '/build/essai-deck-obj/'
BAT = os.environ.get('RUNAWAY_VCVARS32', r'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat')
os.makedirs(OUT, exist_ok=True); os.makedirs(OBJ, exist_ok=True)
for name in ('essai_toucher', 'essai_portage'):
    cmd = 'cmd /c ""%s" >nul 2>&1 && cl /nologo /W3 /utf-8 /O2 /MT /D_CRT_SECURE_NO_WARNINGS "%s" /Fo"%s" /Fe"%s" /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib"' % (
        BAT, os.path.normpath(SRC + name + '.c'), os.path.normpath(OBJ + name + '.obj'), os.path.normpath(OUT + name + '.exe'))
    r = subprocess.run(cmd, capture_output=True, text=True, errors='replace')
    print(r.stdout.strip())
    if r.returncode: raise SystemExit('build of %s failed' % name)
for f in ('runaway_native.exe', 'native_game.dll'): shutil.copy2(ROOT + '/build/' + f, OUT + f)
for f in ('LISEZ-MOI.txt', 'essai_tactile.bat'): shutil.copy2(SRC + f, OUT + f)
print(sorted(os.listdir(OUT)))
