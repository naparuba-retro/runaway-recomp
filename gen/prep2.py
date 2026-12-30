import os as _os; ROOT = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))).replace(chr(92), '/'); BUILD = ROOT + '/build'; DATA = ROOT + '/data'; GEN = ROOT + '/gen'; SRC = ROOT + '/src'; GAME = 'C:/Games/Runaway - A Road Adventure'
import re,collections,json
src=open(DATA + '/cexport/runaway.c',encoding='latin1').read().split('\n')
fi=next(i for i,l in enumerate(src) if l.startswith('void FUN_00401000'))
pre=src[:fi]; body=src[fi:]
decl=re.compile(r'^(?!typedef|struct|union|enum|extern|#)([A-Za-z_][\w ]*?(?:\s*\*+)?)\s*\**\s*(DAT_[0-9a-f]{8}|PTR_\w+?_[0-9a-f]{8}|s_\w+?_[0-9a-f]{8}|u_\w+?_[0-9a-f]{8}|_DAT_[0-9a-f]{8}|PTR_DAT_[0-9a-f]{8}|PTR_s_\w+?_[0-9a-f]{8})\s*(\[[^\]]*\])?\s*(=.*)?;$')
types=collections.defaultdict(collections.Counter)
nodecl=0
for l in pre:
    l2=re.sub(r"\b(s_|u_)[^\s\[;=\*\(]*",lambda m:re.sub(r'[^A-Za-z0-9_]','_',m.group(0)),l)
    m=re.match(r'^(?!typedef|struct|union|enum|extern|#)(.*?)\s*(\**)\s*((?:_?DAT_|PTR_|s_|u_)[A-Za-z0-9_]*?_?([0-9a-f]{8}))\s*(\[[^\]]*\])?\s*(=.*)?;\s*$',l2)
    if not m: continue
    base=m.group(1).strip(); stars=m.group(2); name=m.group(3); addr=m.group(4); arr=m.group(5) or ''
    types[name][(base,stars,arr,addr)]+=1
defs=[];n=0
for name,c in types.items():
    (base,stars,arr,addr),_=c.most_common(1)[0]
    if base=='string' or base.startswith('string'): defs.append(f'#define {name} ((char*)0x{addr})'); continue
    t=(base+' '+stars).strip() if stars else base
    if arr: defs.append(f'#define {name} (({t}*)0x{addr})')
    else: defs.append(f'#define {name} (*({t}*)0x{addr})')
open('globals.h','w',encoding='latin1').write('\n'.join(defs))
print('globals',len(defs),'multi-typed',sum(1 for c in types.values() if len(c)>1))
# typedef/struct section only (no globals)
tp=[l for l in pre if re.match(r'^(typedef|struct|union|enum|\}|\s|$)',l) or l.startswith('#')]
open('types.h','w',encoding='latin1').write('\n'.join(tp))
open('funcs.c','w',encoding='latin1').write('\n'.join(body))
