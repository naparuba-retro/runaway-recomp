import os as _os; ROOT = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))).replace(chr(92), '/'); BUILD = ROOT + '/build'; DATA = ROOT + '/data'; GEN = ROOT + '/gen'; SRC = ROOT + '/src'; GAME = 'C:/Games/Runaway - A Road Adventure'
import re,os,subprocess,sys,json,concurrent.futures as cf
os.chdir(BUILD)
funcs=open('funcs.c',encoding='latin1').read().split('\n')
starts=[i for i,l in enumerate(funcs) if re.match(r'^[A-Za-z_][^;{}=]*\)\s*$',l) and not l.startswith(('if','while','for','switch','else','return'))]
chunks=[]
for a,b in zip(starts,starts[1:]+[len(funcs)]):
    t='\n'.join(funcs[a:b]); m=re.search(r'\b(\w+)\(',funcs[a]); chunks.append((m.group(1) if m else f'f{a}',t))
print('functions',len(chunks))
os.makedirs('fn',exist_ok=True)
open('stdafx.h','w',encoding='latin1').write('#include "prelude.h"\n#include "types.h"\n#include "globals.h"\n')
for i,(n,t) in enumerate(chunks):
    open(f'fn/f{i:04d}.c','w',encoding='latin1').write('#include "stdafx.h"\n'+t+'\n')
json.dump([n for n,_ in chunks],open('fnames.json','w'))
