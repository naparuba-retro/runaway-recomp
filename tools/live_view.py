"""Live view of a native run: serves http://localhost:8765/ showing build/live.raw (dumped by the replayer while build/live.on exists).
Usage: python -I tools/live_view.py"""
import http.server, struct, io, os, time
from PIL import Image
RAW = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'build', 'live.raw')
last = [0, b'']
def frame():
    try:
        st = os.stat(RAW); raw = open(RAW, 'rb').read()
    except OSError: return last[1]
    if len(raw) < 16: return last[1]
    w, h, pitch, bpp = struct.unpack('<IIII', raw[:16]); px = raw[16:]
    if len(px) < pitch * h or w == 0: return last[1]          # file still being written
    if bpp == 32: im = Image.frombuffer('RGBA', (pitch // 4, h), px[:pitch * h], 'raw', 'BGRA', 0, 1).crop((0, 0, w, h)).convert('RGB')
    else: im = Image.frombuffer('RGB', (pitch // 2, h), px[:pitch * h], 'raw', 'BGR;16', 0, 1).crop((0, 0, w, h))
    b = io.BytesIO(); im.save(b, 'JPEG', quality=80); last[1] = b.getvalue(); return last[1]
PAGE = b'''<html><body style="margin:0;background:#111;color:#ccc;font:14px sans-serif"><img id=f style="width:100%;max-width:1024px;display:block;margin:auto"><div id=s style="text-align:center"></div>
<script>let n=0;function r(){const i=new Image();i.onload=()=>{document.getElementById('f').src=i.src;n++;document.getElementById('s').textContent='images: '+n;setTimeout(r,300)};i.onerror=()=>setTimeout(r,1000);i.src='/f.jpg?'+Date.now()}r()</script></body></html>'''
class H(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path.startswith('/f.jpg'):
            d = frame(); self.send_response(200 if d else 204); self.send_header('Content-Type', 'image/jpeg'); self.send_header('Cache-Control', 'no-store'); self.end_headers(); self.wfile.write(d)
        else:
            self.send_response(200); self.send_header('Content-Type', 'text/html'); self.end_headers(); self.wfile.write(PAGE)
    def log_message(self, *a): pass
http.server.ThreadingHTTPServer(('127.0.0.1', 8765), H).serve_forever()
