"""tools: Ghidra, JDK 21 and an embeddable Python (with pefile, capstone) downloaded into <app>/tools. Nothing is installed: zip files are unpacked
into the app folder and used from there (rule: nothing on the system). Versions are pinned with SHA-256."""
import json, os, shutil, sys, urllib.request, zipfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import localenv, download
T = localenv.TOOLS; DL = T + '/_downloads'
GHIDRA = ('ghidra_12.1.3_PUBLIC', 'https://github.com/NationalSecurityAgency/ghidra/releases/download/Ghidra_12.1.3_build/ghidra_12.1.3_PUBLIC_20260817.zip',
          '93a5d11a9ad510622acaaf908c556a7b9b764d338e78a7567f3689bf5081fd54')
JDK = ('jdk-21.0.13.1+2', 'https://github.com/adoptium/temurin21-binaries/releases/download/jdk-21.0.13.1%2B2/OpenJDK21U-jdk_x64_windows_hotspot_21.0.13.1_2.zip',
       'bbebea1469996b276683c9299c227b294f85c847039c82633218186a4ad4fbf2')
PYTHON = ('python-3.11.9', 'https://www.python.org/ftp/python/3.11.9/python-3.11.9-embed-amd64.zip', None)
WHEELS = ['pefile', 'capstone']
def _unzip(f, dest, strip=True):
    tmp = dest + '._tmp'; shutil.rmtree(tmp, ignore_errors=True)
    with zipfile.ZipFile(f) as z: z.extractall(tmp)
    top = os.listdir(tmp); src = tmp + '/' + top[0] if strip and len(top) == 1 and os.path.isdir(tmp + '/' + top[0]) else tmp
    shutil.rmtree(dest, ignore_errors=True); shutil.move(src, dest); shutil.rmtree(tmp, ignore_errors=True)
def _get(spec, progress):
    name, url, sha = spec; dest = T + '/' + name
    if os.path.exists(dest + '/.done'): return dest
    if os.path.exists(dest + '/python.exe'): open(dest + '/.done', 'w').write('ok'); return dest      # unpacked by start.bat: it is the Python running this app, never replace it
    progress('download ' + name); f = download.fetch(url, DL + '/' + os.path.basename(url.split('?')[0]), sha256=sha)
    progress('unpack ' + name); _unzip(f, dest); open(dest + '/.done', 'w').write('ok'); return dest
def ghidra(progress=print): return _get(GHIDRA, progress)
def jdk(progress=print): return _get(JDK, progress)
def python(progress=print):
    d = _get(PYTHON, progress)
    if os.path.exists(d + '/.wheels'): return d
    site = d + '/Lib/site-packages'; os.makedirs(site, exist_ok=True)
    pth = [f for f in os.listdir(d) if f.endswith('._pth')][0]; t = open(d + '/' + pth).read()
    if 'Lib/site-packages' not in t: open(d + '/' + pth, 'w').write(t.rstrip() + '\nLib/site-packages\n')
    for w in WHEELS:
        j = json.load(urllib.request.urlopen('https://pypi.org/pypi/%s/json' % w, timeout=60))
        cands = [u for u in j['urls'] if u['packagetype'] == 'bdist_wheel' and ('win_amd64' in u['filename'] or u['filename'].endswith('none-any.whl')) and ('cp311' in u['filename'] or 'py3-none' in u['filename'] or 'abi3' in u['filename'] or 'py2.py3' in u['filename'])]
        u = cands[0]; progress('download ' + u['filename']); f = download.fetch(u['url'], DL + '/' + u['filename'], sha256=u['digests']['sha256'])
        with zipfile.ZipFile(f) as z: z.extractall(site)
    open(d + '/.wheels', 'w').write('ok'); return d
def d3dx9(progress=print):
    """Direct3D's helper library (Runaway 3), in the app folder, from Microsoft's DirectX redistributable (a fresh Windows does not have it);
    this machine's copy only if the download fails"""
    d = T + '/d3dx9_35'; f = d + '/d3dx9_35.dll'
    if os.path.exists(f): return f
    os.makedirs(d, exist_ok=True); here = os.environ['SystemRoot'] + '/SysWOW64/d3dx9_35.dll'
    import subprocess      # the redistributable is a cabinet of cabinets: only unpacked, never run
    try:
        progress('download directx_Jun2010_redist.exe (Microsoft, environ 100 Mo)')
        r = download.fetch('https://download.microsoft.com/download/8/4/A/84A35BF1-DAFE-4AE8-82AF-AD2AE20B6B14/directx_Jun2010_redist.exe', DL + '/directx_Jun2010_redist.exe')
        ex = os.environ['SystemRoot'] + '/System32/expand.exe'
        data = open(r, 'rb').read(); i = data.find(b'MSCF\0\0\0\0'); whole = d + '/redist.cab'      # the self-extractor is a program with a cabinet inside: expand only reads the cabinet
        while i >= 0 and int.from_bytes(data[i + 8:i + 12], 'little') < 50 << 20: i = data.find(b'MSCF\0\0\0\0', i + 4)
        if i < 0: raise RuntimeError('archive introuvable dans le paquet DirectX')
        open(whole, 'wb').write(data[i:i + int.from_bytes(data[i + 8:i + 12], 'little')])
        subprocess.run([ex, localenv.W(whole), '-F:Aug2007_d3dx9_35_x86.cab', localenv.W(d)], check=True, capture_output=True); os.remove(whole)
        subprocess.run([ex, localenv.W(d + '/Aug2007_d3dx9_35_x86.cab'), '-F:d3dx9_35.dll', localenv.W(d)], check=True, capture_output=True)
        if not os.path.exists(f): raise RuntimeError('d3dx9_35.dll introuvable dans le paquet DirectX')
    except Exception as e:
        if not os.path.exists(here): raise
        progress('téléchargement impossible (%s) : copie de celle de ce PC' % e); shutil.copy(here, f)
    return f
def check():
    """-> {name: bool}"""
    return {n: os.path.exists(T + '/' + s[0] + '/.done') for n, s in (('ghidra', GHIDRA), ('jdk', JDK), ('python', PYTHON))}
if __name__ == '__main__':
    for w in sys.argv[1:] or ['python', 'jdk', 'ghidra']: print(w, globals()[w]())

def pylib(packages, progress=print):
    """pure-Python/ABI3 wheels (with their requirements) unpacked into <app>/runtime/pylib and put on sys.path: nothing is installed anywhere else"""
    import re, io
    lib = T + '/pylib'; os.makedirs(lib, exist_ok=True)
    if lib not in sys.path: sys.path.insert(0, lib)
    done = set(); todo = list(packages)
    def norm(n): return re.sub(r'[-_.]+', '-', n).lower()
    marker = lib + '/.installed'; have = set(open(marker).read().split()) if os.path.exists(marker) else set()
    while todo:
        name = norm(todo.pop())
        if name in done: continue
        done.add(name)
        if name in have: continue
        j = json.load(urllib.request.urlopen('https://pypi.org/pypi/%s/json' % name, timeout=60))
        urls = [u for u in j['urls'] if u['packagetype'] == 'bdist_wheel']
        def ok(u):
            f = u['filename']
            m = re.search(r'-cp3(\d+)-(cp3\d+|abi3)-win_amd64\.whl$', f)
            return f.endswith('none-any.whl') or bool(m and ((m.group(2) == 'cp311' and m.group(1) == '11') or (m.group(2) == 'abi3' and int(m.group(1)) <= 11)))
        cand = [u for u in urls if ok(u)]
        if not cand: raise RuntimeError('pas de wheel Windows pour ' + name)
        u = sorted(cand, key=lambda u: (u['filename'].endswith('none-any.whl') is False and False, u['filename']))[-1]
        progress('download ' + u['filename']); f = download.fetch(u['url'], DL + '/' + u['filename'], sha256=u['digests']['sha256'])
        with zipfile.ZipFile(f) as z:
            z.extractall(lib)
            meta = [n for n in z.namelist() if n.endswith('.dist-info/METADATA')][0]; txt = z.read(meta).decode('utf-8', 'replace')
        for line in txt.splitlines():
            if line.startswith('Requires-Dist:'):
                r = line[14:].strip()
                if 'extra ==' in r: continue
                m = re.match(r'([A-Za-z0-9_.-]+)', r)
                if ';' in r and ('python_version <' in r or ('sys_platform ==' in r and 'win32' not in r) or ('platform_python_implementation ==' in r and 'PyPy' in r)): continue
                if m: todo.append(m.group(1))
        have.add(name); open(marker, 'w').write('\n'.join(sorted(have)))
def ensure_ssh(progress=print):
    try: import paramiko; return paramiko
    except ImportError: pass
    pylib(['paramiko'], progress)
    import importlib; importlib.invalidate_caches(); import paramiko; return paramiko
