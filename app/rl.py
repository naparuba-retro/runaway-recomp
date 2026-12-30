"""rl: what recomplauncher.json runs, through RunawayRecomp.cmd (the builder's web page is not involved).
  prepare --runaway1=<installed game folder> ... [--accept-vs-license]     build with no window, "progress 0.4 text" lines
  play --game=runaway1                                                     start a built game and wait for it
Everything is made under RECOMPLAUNCHER_DATA (else <release>/recompdata): a copy of the builder (tools, work files) in builder/, and a
copy of each game, with its saves, in games/<id>/. The player's own install is only read."""
import hashlib, json, os, shutil, subprocess, sys
SRC = os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace(chr(92), '/')
DATA = (os.environ.get('RECOMPLAUNCHER_DATA') or SRC + '/recompdata').replace(chr(92), '/').rstrip('/')
BUILDER = DATA + '/builder'; GAMEDIR = DATA + '/games'
SOURCE_DIRS = ('app', 'games', 'ghidra', 'gen', 'native', 'seed', 'src', 'lift', 'r3', 'carnet', 'astuces', 'fixes', 'tools')
PYDIR = 'runtime/python-3.11.9'
SAVES = ('SAVEGAME', 'userdata')                                  # never overwritten once the copy has them
NOT_COPIED = ('extracted',)                                       # and essai_*, sauvegarde_*, logs, shortcuts
def say(x, text): print('progress %.2f %s' % (x, text), flush=True)
def fail(text, code=1): print(text, flush=True); sys.exit(code)
def manifest(gid): return json.load(open(SRC + '/games/' + gid + '.json', encoding='utf-8'))

def source_files():
    for d in SOURCE_DIRS:
        for dp, dn, fn in os.walk(SRC + '/' + d):
            dn[:] = sorted(x for x in dn if x != '__pycache__')
            for f in sorted(fn):
                p = dp.replace(chr(92), '/') + '/' + f
                yield p, p[len(SRC) + 1:]
def version():
    """the build version: a game already built from these sources is not built again"""
    h = hashlib.sha256()
    for p, rel in source_files(): h.update(rel.encode('utf-8')); h.update(open(p, 'rb').read())
    return h.hexdigest()
def built(gid, ver):
    d = GAMEDIR + '/' + gid
    try: same = open(d + '/.built').read() == ver
    except OSError: return False
    return same and all(os.path.exists(d + '/' + f) for f in manifest(gid)['outputs'])

def sync_builder():
    for p, rel in source_files():
        t = BUILDER + '/' + rel; os.makedirs(os.path.dirname(t), exist_ok=True); shutil.copy2(p, t)
    if os.path.isdir(SRC + '/' + PYDIR) and not os.path.exists(BUILDER + '/' + PYDIR + '/python.exe'):
        shutil.copytree(SRC + '/' + PYDIR, BUILDER + '/' + PYDIR, dirs_exist_ok=True)
    # a run that was cancelled leaves Ghidra's project lock behind
    for dp, dn, fn in os.walk(BUILDER + '/work'):
        for f in fn:
            if '.lock' in f and os.path.basename(dp) == 'ghidra_proj': os.remove(dp + '/' + f)

def game_files(src):
    for dp, dn, fn in os.walk(src):
        rel = os.path.relpath(dp, src).replace(chr(92), '/'); rel = '' if rel == '.' else rel + '/'
        if not rel: dn[:] = [d for d in dn if d not in NOT_COPIED and not d.startswith('sauvegarde_')]
        for f in fn:
            if not (f.startswith('essai_') or f.lower().endswith(('.log', '.lnk')) or f == 'framelog.txt'): yield dp + '/' + f, rel + f
def copy_game(gid, src, x0, x1):
    dst = GAMEDIR + '/' + gid; had = [s for s in SAVES if os.path.exists(dst + '/' + s)]
    todo = []
    for p, rel in game_files(src):
        if rel.split('/')[0] in had: continue
        t = dst + '/' + rel; size = os.path.getsize(p)
        if not os.path.exists(t) or os.path.getsize(t) != size: todo.append((p, t, size))
    total = sum(s for _, _, s in todo)
    if not todo: return
    os.makedirs(dst, exist_ok=True)
    if shutil.disk_usage(dst).free < total + (1 << 30): fail('Espace libre insuffisant : %d Go nécessaires pour copier %s.' % ((total >> 30) + 2, manifest(gid)['name']))
    done = 0; shown = -1
    for p, t, size in todo:
        os.makedirs(os.path.dirname(t), exist_ok=True); shutil.copy2(p, t + '.part'); os.replace(t + '.part', t); done += size
        pct = done * 100 // max(total, 1)
        if pct != shown: shown = pct; say(x0 + (x1 - x0) * pct / 100, 'Copie de %s (%d %%)' % (manifest(gid)['name'], pct))

def prepare(args):
    ids = sorted(os.path.splitext(f)[0] for f in os.listdir(SRC + '/games') if f.endswith('.json'))
    given = {}; accepted = False
    for a in args:
        if a == '--accept-vs-license': accepted = True
        elif a.startswith('--') and '=' in a and a[2:a.index('=')] in ids: given[a[2:a.index('=')]] = a[a.index('=') + 1:].replace(chr(92), '/').rstrip('/')
        else: fail('Argument inconnu : ' + a)
    say(0.01, 'Vérification'); ver = version()
    todo = [g for g in ids if (g in given or os.path.isdir(GAMEDIR + '/' + g)) and not built(g, ver)]
    if not todo:
        if not any(g in given or os.path.isdir(GAMEDIR + '/' + g) for g in ids): fail('Aucun dossier de jeu fourni.')
        say(1, 'Already built'); return
    sync_builder()
    os.environ['RUNAWAY_APP_DIR'] = BUILDER; sys.path.insert(0, BUILDER + '/app')
    import pipeline, msvc
    for g in todo:                                                       # refuse a wrong folder before any long work
        if g not in given:
            if not os.path.exists(GAMEDIR + '/' + g + '/' + manifest(g)['exe']): fail('Copie incomplète : choisissez à nouveau le dossier de ' + manifest(g)['name'] + '.')
            continue
        bad = [c for c in pipeline.verify(g, given[g])['checks'] if not c[1] and c[0] != 'Espace libre']
        if bad: fail('wrong-input %s %s : %s' % (g, bad[0][0], bad[0][2]), 3)
    if not os.path.exists(msvc.ROOT + '/done.txt') and not accepted:
        fail('Il faut accepter la licence Microsoft Visual Studio (compilateur C) pour construire le jeu.', 2)
    log = pipeline.log; last = {'x': 0.02, 'error': ''}; span = (1 - 0.02) / len(todo)
    for i, g in enumerate(todo):
        x0 = 0.02 + i * span
        if g in given: copy_game(g, given[g], x0, x0 + span * 0.2)
        def show(msg, x0=x0):
            log(msg); step = pipeline.RUNNING['step']
            at = {'tools': 0.2, 'ghidra': 0.35, 'build': 0.75, 'package': 0.95}.get(step, 0.2)
            if step == 'ghidra' and msg.startswith('Ghidra ') and '/' in msg[:10]: at = 0.3 + 0.05 * int(msg[7])
            last['x'] = max(last['x'], x0 + span * at)
            line = str(msg).strip().splitlines()[0][:200] if str(msg).strip() else ''
            if line.startswith('ERREUR'): last['error'] = line
            say(last['x'], line)
        pipeline.log = show
        if not pipeline.run_all(g, GAMEDIR + '/' + g): fail('%s\nLa construction de %s a échoué (détails : %s/logs).' % (last['error'], manifest(g)['name'], BUILDER))
        pipeline.install_local(g, GAMEDIR + '/' + g)
        open(GAMEDIR + '/' + g + '/.built', 'w').write(ver)
        pipeline.log = log
    say(1, 'Terminé')

def play(args):
    gid = next((a[7:] for a in args if a.startswith('--game=')), None)
    if gid is None:                                                      # no game named (Easy Setup skipped): the builder's own page
        return subprocess.call([sys.executable, '-I', SRC + '/app/server.py'])
    d = GAMEDIR + '/' + gid; exe = d + '/' + manifest(gid)['outputs'][0]
    if not os.path.exists(exe): fail('Ce jeu n\'est pas encore construit : ' + manifest(gid)['name'])
    return subprocess.call([exe], cwd=d)

if __name__ == '__main__':
    try: sys.stdout.reconfigure(encoding='utf-8', errors='replace')
    except (AttributeError, ValueError): pass
    cmd = sys.argv[1] if len(sys.argv) > 1 else 'play'
    if cmd == 'prepare': prepare(sys.argv[2:])
    elif cmd == 'play': sys.exit(play(sys.argv[2:]))
    else: fail('Usage : prepare --runaway1=<dossier> ... | play --game=runaway1')
