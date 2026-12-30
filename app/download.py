"""download: files into the app folder only, with resume, size check and SHA-256 (rule: nothing on the system)."""
import hashlib, os, urllib.request
def fetch(url, dest, sha256=None, size=None, progress=None):
    os.makedirs(os.path.dirname(dest), exist_ok=True)
    if os.path.exists(dest) and (size is None or os.path.getsize(dest) == size) and (not sha256 or sha256_of(dest) == sha256.lower()): return dest
    part = dest + '.part'; have = os.path.getsize(part) if os.path.exists(part) else 0
    req = urllib.request.Request(url, headers={'User-Agent': 'runaway-builder', **({'Range': 'bytes=%d-' % have} if have else {})})
    try: r = urllib.request.urlopen(req, timeout=60)
    except urllib.error.HTTPError as e:
        if e.code == 416: have = 0; os.remove(part); r = urllib.request.urlopen(urllib.request.Request(url, headers={'User-Agent': 'runaway-builder'}), timeout=60)
        else: raise
    if have and r.status != 206: have = 0
    total = int(r.headers.get('Content-Length', 0)) + have
    with open(part, 'ab' if have else 'wb') as f:
        got = have
        while True:
            b = r.read(1 << 20)
            if not b: break
            f.write(b); got += len(b)
            if progress: progress(got, total)
    if sha256 and sha256_of(part) != sha256.lower(): os.remove(part); raise RuntimeError('SHA-256 mismatch for ' + url)
    os.replace(part, dest); return dest
def sha256_of(p):
    h = hashlib.sha256()
    with open(p, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''): h.update(b)
    return h.hexdigest()
