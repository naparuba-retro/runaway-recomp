"""sshdeploy: copy the built game to a Steam Deck over SSH/SFTP (paramiko, unpacked in <app>/runtime/pylib).
The password / key passphrase is kept in memory for the call only (never written anywhere). Host keys are remembered in <app>/home/known_hosts."""
import os, posixpath, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import localenv, tools, pipeline
KNOWN = localenv.HOME + '/known_hosts'
DGV = ['DDraw.dll', 'D3D8.dll', 'D3DImm.dll']      # dgVoodoo's DLLs (its .conf alone is harmless)
def connect(host, user='deck', password=None, key_path=None, progress=print):
    pm = tools.ensure_ssh(progress)
    c = pm.SSHClient()
    if os.path.exists(KNOWN): c.load_host_keys(KNOWN)
    class Remember(pm.MissingHostKeyPolicy):
        def missing_host_key(self, client, hostname, key):
            client.get_host_keys().add(hostname, key.get_name(), key); client.save_host_keys(KNOWN)
            progress('Nouvelle machine mémorisée (%s) : empreinte %s' % (hostname, key.get_fingerprint().hex()))
    c.set_missing_host_key_policy(Remember())
    kw = dict(hostname=host, username=user, timeout=15, banner_timeout=15, auth_timeout=20, allow_agent=False, look_for_keys=False)
    if key_path: kw['key_filename'] = key_path; kw['passphrase'] = password or None
    else: kw['password'] = password
    c.connect(**kw); return c
def _home(sftp): return sftp.normalize('.')
def _remote(sftp, path):
    if path.startswith('~'): path = posixpath.join(_home(sftp), path[2:] if path.startswith('~/') else '')
    return path.rstrip('/') or '/'
def inspect(c, remote_dir):
    """-> dict(path, exists, has_game, has_native, dgvoodoo[], free_gb, other_games[])"""
    s = c.open_sftp(); path = _remote(s, remote_dir); r = {'path': path, 'exists': False, 'has_game': False, 'has_native': [], 'dgvoodoo': [], 'free_gb': None}
    try: names = s.listdir(path); r['exists'] = True
    except IOError: names = []
    if r['exists']:
        gs = pipeline.games().values(); r['has_game'] = any(g['exe'] in names for g in gs)
        r['has_native'] = sorted({f for g in gs for f in g['outputs'] if f in names and f.startswith(('runaway', 'native'))})
        r['dgvoodoo'] = [n for n in names if n in DGV]
    parent = path if r['exists'] else posixpath.dirname(path)
    _, o, _ = c.exec_command("df -Pk '%s' | tail -1" % parent.replace("'", ''))
    t = o.read().decode().split()
    if len(t) >= 4 and t[3].isdigit(): r['free_gb'] = round(int(t[3]) / 1048576, 1)
    s.close(); return r
def _mkdirs(s, d):
    parts = []; 
    while d not in ('', '/'):
        try: s.stat(d); break
        except IOError: parts.append(d); d = posixpath.dirname(d)
    for p in reversed(parts): s.mkdir(p)
def send(c, game, local_folder, remote_dir, full=False, rename_dgvoodoo=True, progress=print):
    """files already there with a different content are kept as <name>.bak (once); full=True also uploads the whole game (skipping identical sizes)"""
    ok, d = pipeline._built(game)
    if not ok: raise RuntimeError('rien à envoyer: construisez d\'abord le jeu')
    g = pipeline.games()[game]; s = c.open_sftp(); rd = _remote(s, remote_dir); _mkdirs(s, rd)
    def put(src, rel):
        dst = rd + '/' + rel; _mkdirs(s, posixpath.dirname(dst))
        try: st = s.stat(dst); same = st.st_size == os.path.getsize(src)
        except IOError: st = None; same = False
        if same and rel not in g['outputs']: return False
        if same and rel in g['outputs']:
            import hashlib; h = hashlib.sha256(); _, o, _ = c.exec_command("sha256sum '%s'" % dst.replace("'", '')); rem = o.read().decode().split()[:1]
            if rem and rem[0] == pipeline.sha256(src): return False
        if st is not None and rel in g['outputs']:
            try: s.stat(dst + '.bak')
            except IOError: s.rename(dst, dst + '.bak'); progress('ancienne version gardée : ' + rel + '.bak')
        s.put(src, dst); return True
    n = 0
    if full:
        for src, rel in pipeline._game_files(local_folder, g):
            if rel in g['outputs']: continue
            n += put(src, rel) or 0
            if n and n % 100 == 0: progress('envoi... %d fichiers' % n)
    for f in g['outputs']: progress(('envoyé : ' if put(d + '/' + f, f) else 'déjà à jour : ') + f)
    hints = d + '/astuces'      # the hint notebook's texts (small, sent every time)
    for dp, _, fn in os.walk(hints):
        for x in fn:
            rel = os.path.relpath(dp + '/' + x, d).replace(chr(92), '/'); dst = rd + '/' + rel; _mkdirs(s, posixpath.dirname(dst)); s.put(dp + '/' + x, dst)
    if rename_dgvoodoo:
        for f in DGV:
            try: s.stat(rd + '/' + f); s.rename(rd + '/' + f, rd + '/' + f + '.off'); progress('renommé en .off : ' + f + ' (il masquerait le tactile)')
            except IOError: pass
    s.close(); progress('Terminé : ' + rd); return rd
