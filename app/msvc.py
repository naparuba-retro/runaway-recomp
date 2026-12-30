"""msvc: a portable x86 C compiler (MSVC 14.44 + Windows SDK 10.0.26100 headers/libs) downloaded from Microsoft's own Visual Studio
manifest into <app>/tools/msvc. Nothing is installed (no installer, no registry): the packages are unzipped, and the SDK .msi files are
unpacked by msi.py (pure Python + expand.exe; msiexec is NOT used because it writes into C:\\Windows\\Installer). By downloading you accept Microsoft's licence terms for Build Tools."""
import json, os, re, shutil, sys, zipfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import localenv, download, msi
CHANNEL = 'https://aka.ms/vs/17/release/channel'
VC = 'Microsoft.VC.14.44.17.14.'
VC_PACKAGES = [VC + 'Tools.HostX86.TargetX86.base', VC + 'Tools.HostX86.TargetX86.Res.base', VC + 'CRT.Headers.base', VC + 'CRT.x86.Desktop.base', VC + 'CRT.x86.Store.base']
SDK_PACKAGE = 'Win11SDK_10.0.26100'
SDK_MSIS = ['Windows SDK Desktop Headers x86-x86_en-us.msi', 'Windows SDK Desktop Headers x64-x86_en-us.msi', 'Windows SDK for Windows Store Apps Headers OnecoreUap-x86_en-us.msi', 'Windows SDK Desktop Libs x86-x86_en-us.msi', 'Windows SDK for Windows Store Apps Headers-x86_en-us.msi',
            'Windows SDK for Windows Store Apps Libs-x86_en-us.msi', 'Universal CRT Headers Libraries and Sources-x86_en-us.msi', 'Windows SDK-x86_en-us.msi']
ROOT = localenv.TOOLS + '/msvc'; DL = localenv.TOOLS + '/_downloads/msvc'
def manifest():
    ch = download.fetch(CHANNEL, DL + '/channel.json')      # always the current channel: re-fetched below if older than a day
    c = json.load(open(ch, encoding='utf-8-sig'))
    it = [x for x in c['channelItems'] if x.get('type') == 'Manifest'][0]['payloads'][0]
    p = download.fetch(it['url'], DL + '/VisualStudio.vsman', size=it['size'])
    return {x['id']: x for x in json.load(open(p, encoding='utf-8-sig'))['packages'] if not x.get('language') or x.get('language') == 'en-US'}
def install(progress=print):
    if os.path.exists(ROOT + '/done.txt'): return ROOT
    pk = manifest(); shutil.rmtree(ROOT, ignore_errors=True); os.makedirs(ROOT)
    for pid in VC_PACKAGES:
        for pl in pk[pid]['payloads']:
            progress('download ' + pl['fileName']); f = download.fetch(pl['url'], DL + '/' + pid + '/' + os.path.basename(pl['fileName']), sha256=pl.get('sha256'), size=pl.get('size'))
            with zipfile.ZipFile(f) as z:
                for n in z.namelist():
                    if n.startswith('Contents/') and not n.endswith('/'):
                        d = ROOT + '/' + n[len('Contents/'):]; os.makedirs(os.path.dirname(d), exist_ok=True)
                        with z.open(n) as s, open(d, 'wb') as o: shutil.copyfileobj(s, o)
    pls = {os.path.basename(p['fileName']): p for p in pk[SDK_PACKAGE]['payloads']}
    for name in SDK_MSIS:
        m = pls[name]; d = DL + '/sdk/'; progress('download ' + name)
        f = download.fetch(m['url'], d + name, sha256=m.get('sha256'), size=m.get('size'))
        for cab in set(re.findall(rb'[0-9a-f]{32}\.cab', open(f, 'rb').read())):
            c = pls[cab.decode()]; download.fetch(c['url'], d + cab.decode(), sha256=c.get('sha256'), size=c.get('size'))
        progress('unpack ' + name); msi.extract(f, ROOT + '/sdk', 'expand.exe', lambda c: localenv.run(c, log=localenv.LOGS + '/expand.log'))      # no msiexec: it leaves files in C:\\Windows\\Installer
    open(ROOT + '/done.txt', 'w').write('ok')
    return ROOT
def layout():
    """-> (cl.exe dir, INCLUDE list, LIB list) of the unpacked tree"""
    vc = ROOT + '/VC/Tools/MSVC/' + os.listdir(ROOT + '/VC/Tools/MSVC')[0]
    sdkroot = ROOT + '/sdk/Windows Kits/10'; ver = os.listdir(sdkroot + '/Include')[0]
    inc = [vc + '/include'] + [sdkroot + '/Include/%s/%s' % (ver, x) for x in ('ucrt', 'shared', 'um')]
    lib = [vc + '/lib/x86'] + [sdkroot + '/Lib/%s/%s/x86' % (ver, x) for x in ('ucrt', 'um')]
    return vc + '/bin/Hostx86/x86', inc, lib
def build_env():
    """environment variables to give to cl/link (PATH part, extra vars)"""
    b, inc, lib = layout()
    return [b], {'INCLUDE': ';'.join(localenv.W(x) for x in inc), 'LIB': ';'.join(localenv.W(x) for x in lib), 'VSCMD_ARG_TGT_ARCH': 'x86'}
def write_env_bat():
    """<tools>/msvc/env_x86.bat: sets PATH/INCLUDE/LIB for cl and link (the portable stand-in for vcvars32.bat); returns (bat path, SDK lib dir)"""
    b, inc, lib = layout(); path = ROOT + '/env_x86.bat'
    open(path, 'w').write('@echo off\r\nset "PATH=%s;%%PATH%%"\r\nset "INCLUDE=%s"\r\nset "LIB=%s"\r\n' % (localenv.W(b), ';'.join(localenv.W(x) for x in inc), ';'.join(localenv.W(x) for x in lib)))
    return path, lib[-1]
if __name__ == '__main__': print(install())
