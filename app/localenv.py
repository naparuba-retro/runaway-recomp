"""localenv: everything the app runs gets its home, temp and settings folders INSIDE the app folder (rule: nothing on the system).
run(cmd, ...) starts a program with USERPROFILE/APPDATA/LOCALAPPDATA/TEMP/TMP/HOME redirected to <app>/home; the system PATH is not inherited
(only the Windows folder, which cmd.exe and the DLL loader need)."""
import os, subprocess, sys
APP = os.environ.get('RUNAWAY_APP_DIR') or os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
APP = APP.replace(chr(92), '/')
HOME = APP + '/home'; TOOLS = APP + '/runtime'; WORK = APP + '/work'; LOGS = APP + '/logs'
for d in (HOME, HOME + '/AppData/Roaming', HOME + '/AppData/Local', HOME + '/Temp', TOOLS, WORK, LOGS): os.makedirs(d, exist_ok=True)
def W(p): return p.replace('/', chr(92))
def env(extra_path=(), extra=None):
    sysroot = os.environ.get('SystemRoot', r'C:\Windows')
    e = {'SystemRoot': sysroot, 'windir': sysroot, 'ComSpec': sysroot + r'\System32\cmd.exe', 'PATHEXT': '.COM;.EXE;.BAT;.CMD',
         'USERPROFILE': W(HOME), 'HOME': W(HOME), 'APPDATA': W(HOME + '/AppData/Roaming'), 'LOCALAPPDATA': W(HOME + '/AppData/Local'),
         'TEMP': W(HOME + '/Temp'), 'TMP': W(HOME + '/Temp'), 'TMPDIR': W(HOME + '/Temp'), 'HOMEDRIVE': os.path.splitdrive(HOME)[0] or 'C:', 'HOMEPATH': W(HOME)[2:],
         'PROGRAMDATA': W(HOME + '/ProgramData'), 'PYTHONNOUSERSITE': '1', 'PYTHONDONTWRITEBYTECODE': '1', 'JAVA_TOOL_OPTIONS': '-Duser.home=' + W(HOME),
         'PATH': ';'.join([W(p) for p in extra_path] + [sysroot + r'\System32', sysroot])}
    for k in ('NUMBER_OF_PROCESSORS', 'PROCESSOR_ARCHITECTURE', 'OS', 'USERNAME', 'COMPUTERNAME'):
        if k in os.environ: e[k] = os.environ[k]
    if extra: e.update(extra)
    return e
def run(cmd, cwd=None, extra_path=(), extra=None, log=None, check=True):
    """cmd: list or string; output appended to the log file (path) if given. Returns the exit code."""
    e = env(extra_path, extra)
    if isinstance(cmd, list) and not os.path.isabs(cmd[0]):      # CreateProcess looks in OUR path, not the child's: resolve it in the child's
        import shutil; w = shutil.which(cmd[0], path=e['PATH']); cmd = [w or cmd[0]] + cmd[1:]
    elif isinstance(cmd, str) and not os.path.isabs(cmd.lstrip('"')):
        import shutil, shlex; t = shlex.split(cmd, posix=False); w = shutil.which(t[0], path=e['PATH'])
        if w: cmd = '"%s" %s' % (w, cmd[len(t[0]):].lstrip())
    if log: os.makedirs(os.path.dirname(log), exist_ok=True)
    out = open(log, 'ab') if log else None
    try:
        r = subprocess.run(cmd, cwd=cwd, env=e, stdout=out or None, stderr=subprocess.STDOUT if out else None)
    finally:
        if out: out.close()
    if check and r.returncode: raise RuntimeError('failed (%d): %s' % (r.returncode, cmd if isinstance(cmd, str) else ' '.join(cmd)))
    return r.returncode
