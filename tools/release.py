"""release: the zip to attach to a GitHub release: the tracked files (recomplauncher.json at the top) and the embeddable Python.
Usage: python tools/release.py <version>   ->  out/runaway-recomp-<version>-Windows-x64.zip   (nothing is uploaded)"""
import os, subprocess, sys, zipfile
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); PY = 'runtime/python-3.11.9'
LEFT_OUT = ('recordings/', 'docs/', '.git')
if len(sys.argv) != 2: sys.exit(__doc__)
if not os.path.exists(ROOT + '/' + PY + '/python.exe'): sys.exit('Python embarqué absent : lancez start.bat une fois')
files = [f for f in subprocess.check_output(['git', 'ls-files', '-z'], cwd=ROOT).decode('utf-8').split('\0') if f and not f.startswith(LEFT_OUT)]
for dp, dn, fn in os.walk(ROOT + '/' + PY):
    dn[:] = [d for d in dn if d != '__pycache__']
    files += [os.path.relpath(dp + '/' + f, ROOT).replace(os.sep, '/') for f in fn]
os.makedirs(ROOT + '/out', exist_ok=True); name = 'runaway-recomp-%s-Windows-x64.zip' % sys.argv[1]
with zipfile.ZipFile(ROOT + '/out/' + name, 'w', zipfile.ZIP_DEFLATED) as z:
    for f in files: z.write(ROOT + '/' + f, f)
print('out/%s : %d fichiers' % (name, len(files)))
