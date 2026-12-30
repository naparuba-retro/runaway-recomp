import os as _os; ROOT = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))).replace(chr(92), '/'); BUILD = ROOT + '/build'; DATA = ROOT + '/data'; GEN = ROOT + '/gen'; SRC = ROOT + '/src'; GAME = 'C:/Games/Runaway - A Road Adventure'
import os,subprocess,re,json,collections,concurrent.futures as cf,time
os.chdir(BUILD)
bat=r'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat'
out=subprocess.run(f'cmd /c ""{bat}" >nul 2>&1 && set"',capture_output=True,text=True,shell=True).stdout
env={}
for l in out.splitlines():
    if '=' in l: k,v=l.split('=',1); env[k]=v
files=sorted(f for f in os.listdir('fn') if f.endswith('.c'))
def one(f):
    r=subprocess.run([r'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Tools\MSVC\14.44.35207\bin\Hostx86\x86\cl.exe','/nologo','/w','/TC','/Yustdafx.h','/Fpspike.pch','/Zs','/I.','fn/'+f],capture_output=True,env=env,timeout=120)
    t=r.stdout.decode('cp850','replace')
    errs=re.findall(r'error (C\d+)',t)
    return f,errs,t
t0=time.time(); res={}; msgs={}
with cf.ThreadPoolExecutor(8) as ex:
    for f,errs,t in ex.map(one,files):
        res[f]=errs
        if errs: msgs[f]=t
ok=sum(1 for e in res.values() if not e)
cnt=collections.Counter(c for e in res.values() for c in e)
print('functions',len(res),'compile clean',ok,'with errors',len(res)-ok,'total errors',sum(len(e) for e in res.values()),'time %.0fs'%(time.time()-t0))
print(cnt.most_common(12))
json.dump(res,open('results.json','w'))
json.dump(msgs,open('msgs.json','w'))
