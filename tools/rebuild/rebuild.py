"""rebuild.py: the playable port from the game folder alone (docs/REBUILD.md).
  1. powershell -File tools\\rebuild\\ghidra_chain.ps1 -Exe "<game>\\Runaway.exe" -Work <new empty folder>      (Ghidra: about 40 minutes)
  2. python -I tools/rebuild/rebuild.py --game "<game folder>" --ghidra <that Work folder>/out [--reference <old native_all.inc>]
Writes data/ and build/ inside this repository (a fresh clone is the cleanest), then runs gen/gen_native.py and native/build_native.py:
the result is build/runaway_native.exe + build/native_game.dll (copy both into the game folder; they run against its own data)."""
import argparse, os, re, shutil, subprocess, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace(chr(92), '/')
ap = argparse.ArgumentParser()
ap.add_argument('--game', required=True); ap.add_argument('--ghidra', required=True); ap.add_argument('--reference')
a = ap.parse_args()
game = a.game.replace(chr(92), '/'); gh = a.ghidra.replace(chr(92), '/')
for f in ('Runaway.exe', 'binkw32.dll'): assert os.path.exists(game + '/' + f), 'not a game folder: ' + f
for f in ('decomp_sigs3.c', 'cexport/runaway.c', 'global_ptrs.txt'): assert os.path.exists(gh + '/' + f), 'missing Ghidra output ' + f
env = dict(os.environ); env['RUNAWAY_GAME'] = game
def run(args, cwd=ROOT):
    print('>>', ' '.join(args)); r = subprocess.run(args, cwd=cwd, env=env)
    if r.returncode: sys.exit('failed: ' + ' '.join(args))
def cp(src, dst): os.makedirs(os.path.dirname(dst), exist_ok=True); shutil.copyfile(src, dst)
# 1. the decompiled text the generators read
os.makedirs(ROOT + '/data/pid', exist_ok=True); os.makedirs(ROOT + '/build', exist_ok=True)
run([sys.executable, '-I', ROOT + '/tools/rebuild/pidtext.py', 'apply', gh + '/decomp_sigs3.c', ROOT + '/seed/lab_addrs.txt', ROOT + '/seed/hand_fixes.json',
     ROOT + '/data/pid/decomp.c', ROOT + '/data/pid/decomp_labs.c'])
cp(gh + '/cexport/runaway.c', ROOT + '/data/cexport/runaway.c'); cp(gh + '/global_ptrs.txt', ROOT + '/data/global_ptrs.txt')
cp(ROOT + '/seed/x87_types.json', ROOT + '/data/pid/x87_types.json')
# 2. globals, types, one file per function
run([sys.executable, '-I', ROOT + '/gen/prep2.py'], cwd=ROOT + '/build')
t = open(ROOT + '/build/globals.h', encoding='latin1').read().split('\n')
ov = {re.match(r'#define (\S+) ', l).group(1): l for l in open(ROOT + '/seed/globals_overrides.txt', encoding='latin1').read().split('\n') if l.strip()}
t = [ov.get(re.match(r'#define (\S+) ', l).group(1), l) if l.startswith('#define') else l for l in t]
open(ROOT + '/build/globals.h', 'w', encoding='latin1', newline='').write('\n'.join(t))
run([sys.executable, '-I', ROOT + '/gen/harness.py'])
for f in ('extra.h', 'inits.json', 'room_tag.json', 'handler_exclude.txt'): cp(ROOT + '/seed/' + f, ROOT + '/build/' + f)
# 3. the recompilation
open(ROOT + '/build/x87test.inc', 'w').write('/* generated */\nstatic struct { const char* n; int (*orig)(); int (*rec)(); } x87_list[] = { { 0, 0, 0 } };\n')      # empty list for the optional x87 self test
run([sys.executable, '-I', ROOT + '/gen/gen_native.py'])
if a.reference:
    same = open(a.reference, 'rb').read() == open(ROOT + '/build/native_all.inc', 'rb').read()
    print('native_all.inc identical to the reference:', same)
if os.path.exists(ROOT + '/native/native_extra.c'): os.remove(ROOT + '/native/native_extra.c')
run([sys.executable, '-I', ROOT + '/native/build_native.py'])
try: subprocess.run(['git', 'checkout', '-q', 'native/native_extra.c'], cwd=ROOT)      # the build regenerates this tracked file (git is optional)
except OSError: pass
for f in ('runaway_native.exe', 'native_game.dll'): print(f, os.path.getsize(ROOT + '/build/' + f), 'bytes')
print('done: copy build/runaway_native.exe and build/native_game.dll into', game)
