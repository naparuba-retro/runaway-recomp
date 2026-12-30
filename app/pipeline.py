"""pipeline: the build, step by step, resumable. Every step is idempotent and records its result in work/state.json.
Steps: verify (game folder) -> tools (Python, JDK, Ghidra, MSVC) -> ghidra (8 exports) -> build (generators + compiler) -> package."""
import hashlib, json, os, re, shutil, sys, threading, time, traceback, zipfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import localenv, download, tools, msvc
APP = localenv.APP; WORK = localenv.WORK; STATE = WORK + '/state.json'
LOCK = threading.Lock(); LOG = []; RUNNING = {'step': None}
def log(msg):
    with LOCK:
        LOG.append(time.strftime('%H:%M:%S ') + str(msg)); del LOG[:-400]
    open(localenv.LOGS + '/app.log', 'a', encoding='utf-8').write(time.strftime('%H:%M:%S ') + str(msg) + '\n')
def load():
    try: return json.load(open(STATE))
    except Exception: return {}
def save(st): os.makedirs(WORK, exist_ok=True); json.dump(st, open(STATE, 'w'), indent=1)
def games():
    return {os.path.splitext(f)[0]: json.load(open(APP + '/games/' + f, encoding='utf-8')) for f in sorted(os.listdir(APP + '/games')) if f.endswith('.json')}
def sha256(p):
    h = hashlib.sha256()
    with open(p, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''): h.update(b)
    return h.hexdigest()
def candidates():
    """installs of a supported game in the usual places (read-only look): [(game_id, folder)]"""
    out = []; gs = games()
    for r in ('C:/GOG Games', 'C:/Program Files (x86)/GOG Galaxy/Games', 'C:/Program Files/GOG Galaxy/Games', 'D:/GOG Games', 'E:/GOG Games', 'C:/Games', 'D:/Games'):
        if not os.path.isdir(r): continue
        for d in os.listdir(r):
            for gid, g in gs.items():
                for name, want in [(g['exe'], g['files'].get(g['exe']))] if g.get('exe') else []:      # the program alone: the games share some libraries
                    p = r + '/' + d + '/' + name
                    if os.path.exists(p) and os.path.getsize(p) == want['size']: out.append((gid, r + '/' + d)); break
                else: continue
                break
    return out
def verify(game_id, folder):
    """-> dict(ok, checks=[(label, ok, detail)])"""
    g = games()[game_id]; checks = []; folder = folder.rstrip('/\\')
    if not os.path.isdir(folder): return {'ok': False, 'checks': [('Dossier', False, 'introuvable')]}
    for name, want in g['files'].items():
        p = folder + '/' + name
        if not os.path.exists(p): checks.append((name, False, 'absent')); continue
        if os.path.getsize(p) != want['size']: checks.append((name, False, 'taille différente (%d au lieu de %d): autre version ?' % (os.path.getsize(p), want['size']))); continue
        ok = sha256(p) == want['sha256']; checks.append((name, ok, 'version reconnue' if ok else 'empreinte différente: autre version ?'))
    for d in g['folders']:
        n = len(os.listdir(folder + '/' + d)) if os.path.isdir(folder + '/' + d) else 0
        checks.append((d + '/', n > 0, '%d fichiers' % n if n else 'absent ou vide'))
    free = shutil.disk_usage(APP).free // (1 << 30); checks.append(('Espace libre', free >= 15, '%d Go (15 Go conseillés)' % free))
    return {'ok': all(c[1] for c in checks), 'checks': checks}
def _step_ghidra(game, folder, progress):
    g = tools.ghidra(); j = tools.jdk(); py = tools.python()
    out = WORK + '/' + game + '/ghidra_out'; proj = WORK + '/' + game + '/ghidra_proj'; logd = localenv.LOGS + '/' + game
    for d in (out + '/cexport', proj, logd): os.makedirs(d, exist_ok=True)
    # scripts: Runaway 1 uses the repo's own ghidra/ folder (hand signatures of R1); other games get a copy with empty signature lists, unless seed/<game>/ has them
    gsd = APP + '/ghidra'; gseed = APP + '/seed/' + game
    if game != 'runaway1':
        gsd = WORK + '/' + game + '/ghidra_scripts'; os.makedirs(gsd, exist_ok=True)
        for f in os.listdir(APP + '/ghidra'):
            if f.endswith('.java'): shutil.copyfile(APP + '/ghidra/' + f, gsd + '/' + f)
        for f in ('sigs.txt', 'retint.txt'):
            src = gseed + '/' + f
            open(gsd + '/' + f, 'wb').write(open(src, 'rb').read() if os.path.exists(src) else b'')
    gs = localenv.W(gsd); hl = g + '/support/analyzeHeadless.bat'; exe = localenv.W(folder + '/' + games()[game]['exe']); en = games()[game]['exe']
    P = lambda *a: localenv.W(out + '/' + '/'.join(a))
    labs = APP + '/seed/lab_addrs.txt' if game == 'runaway1' else gseed + '/lab_addrs.txt'
    steps = [('1_import', ['-import', exe, '-scriptPath', gs, '-postScript', 'ExportDecomp.java', P('decomp.c')], 'decomp.c'),
             ('2_cexport', ['-process', en, '-noanalysis', '-scriptPath', gs, '-postScript', 'ExportC.java', P('cexport', 'runaway.c')], 'cexport/runaway.c'),
             ('3_labs', ['-process', en, '-noanalysis', '-scriptPath', gs, '-postScript', 'CreateLabs.java', '@LABS@', P('decomp_labs.c')], 'decomp_labs.c'),
             ('4_pid', ['-process', en, '-noanalysis', '-scriptPath', gs, '-postScript', 'ExportDecompPid.java', P('decomp_pid.c')], 'decomp_pid.c')]
    for n in (1, 2, 3): steps.append(('%d_sigs%d' % (4 + n, n), ['-process', en, '-noanalysis', '-scriptPath', gs, '-postScript', 'ExportDecompSigs.java', P('decomp_sigs%s.c' % ('' if n == 1 else n))], 'decomp_sigs%s.c' % ('' if n == 1 else n)))
    steps.append(('8_globalptrs', ['-process', en, '-noanalysis', '-scriptPath', gs, '-postScript', 'ExportGlobalPtrs.java', P('global_ptrs.txt')], 'global_ptrs.txt'))
    st = load(); done = st.setdefault(game, {}).setdefault('ghidra', {})
    for i, (name, args, outfile) in enumerate(steps):
        if done.get(name) and os.path.exists(out + '/' + outfile): progress('Ghidra %s: déjà fait' % name); continue
        progress('Ghidra %d/8 (%s)...' % (i + 1, name)); t = time.time()
        if name == '3_labs':      # the jump-target labels: the list of the game (seed), else every LAB_ the plain export refers to
            if not os.path.exists(labs):
                labs = WORK + '/' + game + '/lab_addrs.txt'
                txt = open(out + '/decomp.c', encoding='latin1').read()
                open(labs, 'w').write('\n'.join(sorted(set(re.findall(r'\bLAB_([0-9a-f]{8})\b', txt)))) + '\n')
            args = [localenv.W(labs) if x == '@LABS@' else x for x in args]
        localenv.run([hl, localenv.W(proj), "runaway" if game == "runaway1" else game] + args, extra={'JAVA_HOME': localenv.W(j), 'GHIDRA_JAVA_HOME': localenv.W(j)}, log=logd + '/' + name + '.log')
        done[name] = int(time.time() - t); save(st)
    return out
def _build_dir(game):
    """where the built files are: Runaway 1 builds in <app>/build; a translated game in <work>/<game>/build (each game its own)"""
    return WORK + '/' + game + '/build' if games()[game].get('method') == 'lift' else APP + '/build'
def _step_build(game, folder, ghidra_out, progress):
    py = tools.python() + '/python.exe'; bat, sdklib = msvc.write_env_bat()
    if games()[game].get('method') == 'lift':
        bd = _build_dir(game); os.makedirs(bd, exist_ok=True)
        progress('Traduction du programme et compilation (quelques minutes)...')
        x = {'RUNAWAY_VCVARS32': localenv.W(bat), 'RUNAWAY_GAME': folder.replace(chr(92), '/'), 'RUNAWAY_BUILD': bd}
        if 'd3dx9_35.dll' in games()[game]['outputs']: x['RUNAWAY_D3DX9'] = tools.d3dx9(progress)
        src = APP + '/' + games()[game].get('source', '.')      # each translated game may have its own engine folder
        localenv.run([py, '-I', src + '/lift/build.py'], cwd=APP, extra=x, log=localenv.LOGS + '/%s/build.log' % game)
        return
    x = {'RUNAWAY_VCVARS32': localenv.W(bat), 'RUNAWAY_SDKLIB': sdklib, 'RUNAWAY_GAME': folder.replace(chr(92), '/')}
    progress('Génération et compilation (10 à 20 minutes)...')
    localenv.run([py, '-I', APP + '/tools/rebuild/rebuild.py', '--game', folder, '--ghidra', ghidra_out], cwd=APP, extra=x, log=localenv.LOGS + '/%s/build.log' % game)
def copy_hints(game, dest):
    """the hint notebook's texts (astuces/r1, r2, r3), beside the game's exe: <dest>/astuces/rN"""
    n = 'r' + game[-1]; src = APP + '/astuces/' + n
    if os.path.isdir(src): shutil.copytree(src, dest + '/astuces/' + n, dirs_exist_ok=True)
def _step_package(game, folder, progress):
    g = games()[game]; outd = APP + '/out/' + game; os.makedirs(outd + '/windows', exist_ok=True); os.makedirs(outd + '/deck', exist_ok=True)
    for f in g['outputs']:
        src = _build_dir(game) + '/' + f
        if not os.path.exists(src): raise RuntimeError('fichier construit introuvable: ' + f)
        shutil.copy2(src, outd + '/windows/' + f); shutil.copy2(src, outd + '/deck/' + f)
    copy_hints(game, outd + '/windows'); copy_hints(game, outd + '/deck')
    open(outd + '/deck/LISEZ-MOI.txt', 'w', encoding='utf-8').write(
        ('ATTENTION : ' + g['note'] + '\n\n' if g.get('note') else '') +
        'Version Steam Deck : copiez ces fichiers dans le dossier du jeu installé (sur le Deck), à côté de %s.\n'
        'Dans Steam (mode Bureau) : Ajouter un jeu non-Steam -> %s, puis Propriétés -> Compatibilité -> Proton.\n' % (g['exe'], g['outputs'][0]) +
        ('Le tactile et la mise à l\'échelle de l\'écran s\'activent tout seuls sous Proton.\n' if g.get('touch', True) else ''))
    return outd
def run_all(game, folder, steps=('tools', 'ghidra', 'build', 'package')):
    def progress(m): log(m)
    try:
        if folder and folder != '-': st = load(); st.setdefault(game, {})['folder'] = folder; save(st)
        lift = games()[game].get('method') == 'lift'      # translated straight from the exe: no Java, no Ghidra
        if 'tools' in steps:
            RUNNING['step'] = 'tools'; tools.python(progress)
            if not lift: tools.jdk(progress); tools.ghidra(progress)
            msvc.install(progress)
        if 'ghidra' in steps and not lift:
            RUNNING['step'] = 'ghidra'; out = _step_ghidra(game, folder, progress)
        else: out = WORK + '/' + game + '/ghidra_out'
        if 'build' in steps: RUNNING['step'] = 'build'; _step_build(game, folder, out, progress)
        if 'package' in steps: RUNNING['step'] = 'package'; o = _step_package(game, folder, progress); progress('Terminé: ' + o)
        RUNNING['step'] = None; return True
    except Exception as e:
        log('ERREUR: %s' % e); log(traceback.format_exc()[-600:]); RUNNING['step'] = 'error'; return False
def start(game, folder, steps=('tools', 'ghidra', 'build', 'package')):
    if RUNNING['step'] not in (None, 'error'): return False
    RUNNING['step'] = 'starting'; threading.Thread(target=run_all, args=(game, folder, steps), daemon=True).start(); return True

# ---- step 5: play on this PC, or copy for the Steam Deck ------------------------------------------------------------------------------------
import subprocess
PLAY = {'proc': None}
def _built(game):
    d = APP + '/out/' + game + '/windows'; g = games()[game]
    return all(os.path.exists(d + '/' + f) for f in g['outputs']), d
def apply_fixes(game, folder):
    """replaces the data files the publisher shipped broken (games/<game>.json "fixes"), only when the file is exactly the known bad one;
    the old file is kept as <name>.bak.  -> list of what was fixed"""
    done = []
    for x in games()[game].get('fixes', []):
        p = folder.rstrip('/\\') + '/' + x['file']
        if not os.path.exists(p) or sha256(p) != x['bad_sha256']: continue
        with zipfile.ZipFile(APP + '/' + x['archive']) as z: data = z.read(x['member'])
        if hashlib.sha256(data).hexdigest() != x['good_sha256']: raise RuntimeError('correctif abîmé: ' + x['archive'])
        if not os.path.exists(p + '.bak'): shutil.copy2(p, p + '.bak')
        open(p + '.new', 'wb').write(data); os.replace(p + '.new', p)
        done.append(x['label']); log('Correctif appliqué : ' + x['label'])
    return done
def install_local(game, folder):
    """copies the built loader and game dll next to the original exe; a different file already there is kept as <name>.bak (once)"""
    ok, d = _built(game)
    if not ok: raise RuntimeError('rien à installer: construisez d\'abord le jeu')
    apply_fixes(game, folder)
    done = []
    for f in games()[game]['outputs']:
        dst = folder + '/' + f
        if os.path.exists(dst) and sha256(dst) != sha256(d + '/' + f):
            if not os.path.exists(dst + '.bak'): shutil.copy2(dst, dst + '.bak'); done.append(f + ' (ancienne version gardée en .bak)')
        shutil.copy2(d + '/' + f, dst)
    copy_hints(game, folder)
    log('Installé dans ' + folder + ' : ' + ', '.join(games()[game]['outputs']) + (' ; ' + '; '.join(done) if done else ''))
def launch_local(game, folder):
    """starts the game (normal environment: it is a game, not a build tool); only one at a time"""
    if PLAY['proc'] and PLAY['proc'].poll() is None: return {'running': True, 'pid': PLAY['proc'].pid}
    exe = folder + '/' + games()[game]['outputs'][0]
    if not os.path.exists(exe): raise RuntimeError('installez d\'abord le jeu dans le dossier')
    PLAY['proc'] = subprocess.Popen([exe], cwd=folder); log('Jeu lancé (pid %d)' % PLAY['proc'].pid)
    return {'running': True, 'pid': PLAY['proc'].pid}
def playing(): return bool(PLAY['proc'] and PLAY['proc'].poll() is None)
def _skip(f): return f.endswith(('.dgvoodoo-off', '.bak', '.log', '.lnk')) or f in ('dgVoodoo.conf', 'DDraw.dll', 'D3D8.dll', 'D3DImm.dll')      # dgVoodoo files would hide the tactile layer's screen
def _game_files(folder, g):
    """(src, relative path) of what the Deck needs: the game's own folders (manifest) + SAVEGAME + loose top-level files; not my extras (extracted/, logs, ...)"""
    keep = set(g['folders']) | {'SAVEGAME', 'userdata'}
    for f in os.listdir(folder):
        p = folder + '/' + f
        if os.path.isfile(p):
            if not _skip(f) and not f.startswith('essai_') and f not in g['outputs'] and f != 'runaway_cmp.exe': yield p, f
        elif f in keep:
            for dp, dn, fn in os.walk(p):
                for x in fn:
                    if not _skip(x): yield dp + '/' + x, os.path.relpath(dp + '/' + x, folder).replace(chr(92), '/')
def deck_copy(game, folder, dest, full):
    """B1+B2: <dest>/<game name>/ with the two built files and a guide; with full=True also the whole game (the Deck needs it all)"""
    ok, d = _built(game)
    if not ok: raise RuntimeError('rien à copier: construisez d\'abord le jeu')
    apply_fixes(game, folder)
    g = games()[game]; root = dest.rstrip('/\\') + '/' + g['name'].replace(':', ' -') + (' (Steam Deck)')
    if not os.path.isdir(dest): raise RuntimeError('dossier de destination introuvable: ' + dest)
    need = (sum(os.path.getsize(p) for p, _ in _game_files(folder, g)) if full else 0) + (50 << 20)
    if shutil.disk_usage(dest).free < need: raise RuntimeError('pas assez de place sur la destination (%d Mo nécessaires)' % (need >> 20))
    target = root + '/' + (os.path.basename(folder.rstrip('/\\')) if full else '_a_copier_dans_le_dossier_du_jeu'); os.makedirs(target, exist_ok=True)
    if full:
        log('Copie du jeu entier vers ' + target); n = 0
        for src, rel in _game_files(folder, g):
            t = target + '/' + rel; os.makedirs(os.path.dirname(t), exist_ok=True)
            if not os.path.exists(t) or os.path.getsize(t) != os.path.getsize(src): shutil.copy2(src, t)
            n += 1
            if n % 500 == 0: log('copie... %d fichiers' % n)
    for f in g['outputs']: shutil.copy2(d + '/' + f, target + '/' + f)
    copy_hints(game, target)
    if not full:      # the Deck's own install has the broken data files too: send the repaired ones along
        for x in g.get('fixes', []):
            p = folder + '/' + x['file']
            if os.path.exists(p) and sha256(p) == x['good_sha256']:
                os.makedirs(os.path.dirname(target + '/' + x['file']), exist_ok=True); shutil.copy2(p, target + '/' + x['file'])
    open(root + '/LISEZ-MOI.txt', 'w', encoding='utf-8').write(
        'RUNAWAY sur Steam Deck (tactile)\n\n' +
        ('Le dossier "%s" contient le jeu complet avec la version tactile : copiez-le tel quel sur le Deck (par exemple dans ~/Games/).\n' % os.path.basename(target) if full else
         'Copiez le contenu de "_a_copier_dans_le_dossier_du_jeu" dans le dossier du jeu déjà installé sur le Deck, à côté de %s.\n' % g['exe']) +
        '\nDans Steam, en mode Bureau :\n 1. Jeux > Ajouter un jeu non-Steam à ma bibliothèque > Parcourir > choisir %s (dans le dossier du jeu).\n' % g['outputs'][0] +
        ' 2. Propriétés du raccourci > Compatibilité > Forcer l\'utilisation de Proton (Proton 9 ou plus récent / Experimental).\n'
        ' 3. Revenir en mode Jeu et lancer : le tactile et la mise à l\'échelle 1280x800 s\'activent tout seuls.\n\n'
        'Le doigt n\'arrive au jeu qu\'en mode Jeu (pas en mode Bureau).\n'
        'Gestes : toucher bref = action par défaut ; maintenir = les deux actions, glisser sur l\'une ; bouton B = quitter une énigme.\n'
        'Les fichiers dgVoodoo (DDraw.dll, D3D8.dll...) ne doivent pas être dans le dossier : ils masquent la couche tactile.\n')
    log('Prêt : ' + root); return root
