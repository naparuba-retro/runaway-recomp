"""rl: what recomplauncher.json runs, through RunawayRecomp.cmd: it opens the builder's own window (build, install, send to the
Steam Deck).  The launcher builds nothing itself.  The builder works in RECOMPLAUNCHER_DATA/builder (else <release>/recompdata/builder),
so the downloaded tools and the built games stay there when the launcher replaces the release."""
import os, shutil, subprocess, sys
SRC = os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace(chr(92), '/')
DATA = (os.environ.get('RECOMPLAUNCHER_DATA') or SRC + '/recompdata').replace(chr(92), '/').rstrip('/')
BUILDER = DATA + '/builder'
SOURCE_DIRS = ('app', 'games', 'ghidra', 'gen', 'native', 'seed', 'src', 'lift', 'r3', 'carnet', 'astuces', 'fixes', 'tools')
PYDIR = 'runtime/python-3.11.9'
def source_files():
    for d in SOURCE_DIRS:
        for dp, dn, fn in os.walk(SRC + '/' + d):
            dn[:] = sorted(x for x in dn if x != '__pycache__')
            for f in sorted(fn):
                p = dp.replace(chr(92), '/') + '/' + f
                yield p, p[len(SRC) + 1:]
def sync_builder():
    for p, rel in source_files():
        t = BUILDER + '/' + rel; os.makedirs(os.path.dirname(t), exist_ok=True); shutil.copy2(p, t)
    if os.path.isdir(SRC + '/' + PYDIR) and not os.path.exists(BUILDER + '/' + PYDIR + '/python.exe'):
        shutil.copytree(SRC + '/' + PYDIR, BUILDER + '/' + PYDIR, dirs_exist_ok=True)
    # a run that was cancelled leaves Ghidra's project lock behind
    for dp, dn, fn in os.walk(BUILDER + '/work'):
        for f in fn:
            if '.lock' in f and os.path.basename(dp) == 'ghidra_proj': os.remove(dp + '/' + f)

def app(args):
    sync_builder()
    e = dict(os.environ); home = (BUILDER + '/home').replace('/', os.sep)      # as start.bat: nothing on the system
    for k, d in (('USERPROFILE', ''), ('APPDATA', 'AppData/Roaming'), ('LOCALAPPDATA', 'AppData/Local'), ('TEMP', 'Temp'), ('TMP', 'Temp')):
        e[k] = os.path.normpath(os.path.join(home, d)); os.makedirs(e[k], exist_ok=True)
    return subprocess.call([sys.executable, '-I', BUILDER + '/app/server.py'] + args, env=e)

if __name__ == '__main__':
    sys.exit(app(sys.argv[1:]))
