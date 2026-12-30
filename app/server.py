"""server: the app's window. A small web page served on 127.0.0.1 only (no tkinter in the embeddable Python), opened in the default browser.
Usage: python app/server.py"""
import json, os, secrets, subprocess, sys, threading, webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import localenv, pipeline, tools, msvc, art, sshdeploy
TOKEN = secrets.token_urlsafe(12)
PAGE = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'page.html'), encoding='utf-8').read()
def browse():
    ps = "Add-Type -AssemblyName System.Windows.Forms; $d = New-Object System.Windows.Forms.FolderBrowserDialog; $d.Description = 'Dossier du jeu'; if ($d.ShowDialog() -eq 'OK') { $d.SelectedPath }"
    r = subprocess.run(['powershell', '-NoProfile', '-STA', '-Command', ps], capture_output=True, text=True, env=localenv.env([os.environ.get('SystemRoot', 'C:\\Windows') + '\\System32\\WindowsPowerShell\\v1.0']))
    return r.stdout.strip()
def state():
    st = pipeline.load(); ck = tools.check(); ck['msvc'] = os.path.exists(msvc.ROOT + '/done.txt')
    out = {g: os.path.exists(localenv.APP + '/out/' + g + '/windows') for g in pipeline.games()}
    return {'games': {k: {'name': v['name'], 'gog_id': v['gog_id'], 'available': v.get('available', True), 'method': v.get('method', 'ghidra'), 'exe': v['exe'], 'outputs': v['outputs'], 'note': v.get('note', '')} for k, v in pipeline.games().items()}, 'state': st, 'tools': ck, 'running': pipeline.RUNNING['step'], 'log': pipeline.LOG[-60:],
            'candidates': pipeline.candidates(), 'built': out, 'playing': pipeline.playing(), 'app': localenv.APP}
class H(BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def _send(self, code, body, ctype='application/json'):
        b = body if isinstance(body, bytes) else body.encode('utf-8'); self.send_response(code); self.send_header('Content-Type', ctype + '; charset=utf-8'); self.send_header('Content-Length', str(len(b))); self.end_headers(); self.wfile.write(b)
    def _auth(self): return self.headers.get('X-Token') == TOKEN or ('t=' + TOKEN) in self.path
    def do_GET(self):
        if self.path.split('?')[0] == '/': return self._send(200, PAGE.replace('__TOKEN__', TOKEN), 'text/html') if ('t=' + TOKEN) in self.path else self._send(403, 'token')
        if self.path.startswith('/art/'):
            p = art.ART + '/' + self.path[5:].split('?')[0]
            if '..' not in p and os.path.isfile(p): return self._send(200, open(p, 'rb').read(), 'image/jpeg')
            return self._send(404, '')
        if not self._auth(): return self._send(403, '{}')
        if self.path.startswith('/api/state'): return self._send(200, json.dumps(state()))
        self._send(404, '{}')
    def do_POST(self):
        if not self._auth(): return self._send(403, '{}')
        n = int(self.headers.get('Content-Length', 0)); d = json.loads(self.rfile.read(n) or b'{}')
        if self.path == '/api/verify': return self._send(200, json.dumps(pipeline.verify(d['game'], d['folder'])))
        if self.path == '/api/browse': return self._send(200, json.dumps({'folder': browse()}))
        if self.path == '/api/start': return self._send(200, json.dumps({'started': pipeline.start(d['game'], d['folder'], tuple(d.get('steps') or ('tools', 'ghidra', 'build', 'package')))}))
        if self.path in ('/api/install', '/api/launch', '/api/deckcopy'):
            try:
                if self.path == '/api/install': pipeline.install_local(d['game'], d['folder']); r = {'ok': True}
                elif self.path == '/api/launch': r = pipeline.launch_local(d['game'], d['folder'])
                else:
                    if pipeline.RUNNING['step'] not in (None, 'error'): return self._send(200, json.dumps({'ok': False, 'error': 'une opération est déjà en cours'}))
                    pipeline.RUNNING['step'] = 'copy'
                    def job():
                        try: pipeline.deck_copy(d['game'], d['folder'], d['dest'], bool(d.get('full')))
                        except Exception as e: pipeline.log('ERREUR: %s' % e)
                        finally: pipeline.RUNNING['step'] = None
                    threading.Thread(target=job, daemon=True).start(); r = {'ok': True}
                return self._send(200, json.dumps(r))
            except Exception as e: pipeline.log('ERREUR: %s' % e); return self._send(200, json.dumps({'ok': False, 'error': str(e)}))
        if self.path in ('/api/ssh/test', '/api/ssh/send'):
            def conn(): return sshdeploy.connect(d['host'].strip(), (d.get('user') or 'deck').strip(), d.get('password') or None, (d.get('key') or '').strip() or None, pipeline.log)
            if self.path == '/api/ssh/test':
                try: c = conn(); r = sshdeploy.inspect(c, d['dir']); c.close(); return self._send(200, json.dumps({'ok': True, 'info': r}))
                except Exception as e: return self._send(200, json.dumps({'ok': False, 'error': '%s: %s' % (type(e).__name__, e)}))
            if pipeline.RUNNING['step'] not in (None, 'error'): return self._send(200, json.dumps({'ok': False, 'error': 'une opération est déjà en cours'}))
            pipeline.RUNNING['step'] = 'ssh'
            def job():
                try:
                    c = conn(); sshdeploy.send(c, d['game'], d['folder'], d['dir'], bool(d.get('full')), bool(d.get('dgv', True)), pipeline.log); c.close()
                except Exception as e: pipeline.log('ERREUR: %s: %s' % (type(e).__name__, e))
                finally: pipeline.RUNNING['step'] = None
            threading.Thread(target=job, daemon=True).start(); return self._send(200, json.dumps({'ok': True}))
        if self.path == '/api/open': 
            p = {'out': localenv.APP + '/out/' + d['game'], 'logs': localenv.LOGS}.get(d['what'])
            if p and os.path.isdir(p): os.startfile(localenv.W(p))
            return self._send(200, '{}')
        self._send(404, '{}')
def open_window(url):
    """a real app window: Edge in --app mode (no tabs, no address bar) with its profile INSIDE the app folder; falls back to the default browser. Returns the process or None."""
    for e in (r'C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe', r'C:\Program Files\Microsoft\Edge\Application\msedge.exe'):
        if os.path.exists(e):
            prof = localenv.W(localenv.HOME + '/edge-profile'); os.makedirs(prof, exist_ok=True)
            return subprocess.Popen([e, '--app=' + url, '--user-data-dir=' + prof, '--window-size=1180,920', '--no-first-run', '--no-default-browser-check', '--disable-sync'], env=localenv.env())
    webbrowser.open(url); return None
if __name__ == '__main__':
    art.fetch_all([g['gog_id'] for g in pipeline.games().values()])
    srv = ThreadingHTTPServer(('127.0.0.1', 0), H); url = 'http://127.0.0.1:%d/?t=%s' % (srv.server_port, TOKEN)
    print('Runaway Builder:', url); sys.stdout.flush()
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    if '--no-browser' in sys.argv: threading.Event().wait()
    w = open_window(url)
    if w: w.wait(); os._exit(0)      # closing the window ends the app
    threading.Event().wait()
