"""art: the game pictures shown in the window are fetched at run time from GOG's public product API into <app>/runtime/art (never shipped in the repository)."""
import json, os, sys, threading, urllib.request
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import localenv, download
ART = localenv.TOOLS + '/art'
def _fmt(shot, name):
    for f in shot.get('formatted_images', []):
        if f['formatter_name'] == name: return f['image_url']
def fetch(gog_id):
    d = ART + '/' + gog_id
    if os.path.exists(d + '/done'): return
    os.makedirs(d, exist_ok=True)
    j = json.load(urllib.request.urlopen(urllib.request.Request('https://api.gog.com/products/%s?expand=screenshots' % gog_id, headers={'User-Agent': 'runaway-builder'}), timeout=30))
    u = lambda x: 'https:' + x if x.startswith('//') else x
    download.fetch(u(j['images']['background']), d + '/background.jpg')
    download.fetch(u(j['images']['logo2x'] if 'logo2x' in j['images'] else j['images']['logo']), d + '/logo.jpg')
    for i, s in enumerate(j.get('screenshots', [])[:6]):
        url = _fmt(s, 'ggvgl_2x') or _fmt(s, 'ggvgl')
        if url: download.fetch(url, d + '/shot%d.jpg' % i)
    open(d + '/done', 'w').write('ok')
def fetch_all(ids):
    def run():
        for i in ids:
            try: fetch(i)
            except Exception as e: print('art', i, e)
    threading.Thread(target=run, daemon=True).start()
