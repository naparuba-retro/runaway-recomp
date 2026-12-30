"""syscheck: proof that a run wrote NOTHING outside the app folder. snapshot() before, diff() after: lists every file created or changed
in the usual places (user profile, %TEMP%, %APPDATA%, %LOCALAPPDATA%, ProgramData, Windows\\Installer, Windows\\Temp), minus a noise filter
(browsers, drivers, other programs running at the same time). Usage: python syscheck.py snap out.json | python syscheck.py diff out.json"""
import json, os, sys
NOISE = ('\\Google\\', '\\Microsoft\\Edge', '\\Packages\\', '\\Code\\', 'Crashpad', 'CrashDumps', '\\WebCache', '\\INetCache', '\\Notifications', 'Steam', 'discord', 'Mozilla',
         'NVIDIA', 'D3DSCache', '\\Dell\\', 'USOShared', 'USOPrivate', 'Bitwarden', 'GOG.com', '\\Claude', '\\claude\\', 'ConnectedDevicesPlatform', '\\Microsoft\\Windows\\', 'Temp\\.net', 'IconCache', 'Thumbcache')
def roots():
    e = os.environ; r = [e.get('TEMP'), e.get('APPDATA'), e.get('LOCALAPPDATA'), e.get('USERPROFILE'), 'C:\\ProgramData', 'C:\\Windows\\Installer', 'C:\\Windows\\Temp']
    return [x for x in r if x and os.path.isdir(x)]
def snapshot():
    snap = {}
    for r in roots():
        top = r == os.environ.get('USERPROFILE')
        for dp, dn, fn in os.walk(r):
            if top and dp == r: dn[:] = [d for d in dn if d.startswith('.')]      # the profile: only its dot folders (.ghidra, .config, ...) and loose files
            if any(n in dp for n in NOISE): dn[:] = []; continue
            for f in fn:
                p = os.path.join(dp, f)
                try: st = os.stat(p); snap[p] = (st.st_mtime_ns, st.st_size)
                except OSError: pass
    return snap
def diff(old, new):
    return sorted(p for p in new if (p not in old or old[p] != new[p]) and not any(n in p for n in NOISE))
if __name__ == '__main__':
    if sys.argv[1] == 'snap': json.dump(snapshot(), open(sys.argv[2], 'w'))
    else:
        old = {k: tuple(v) for k, v in json.load(open(sys.argv[2])).items()}; d = diff(old, snapshot())
        print(len(d), 'new or changed files outside the app'); [print(' ', p) for p in d[:60]]
