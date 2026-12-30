import os as _os; _REPO = _os.path.dirname(_os.path.dirname(_os.path.dirname(_os.path.abspath(__file__)))).replace(chr(92), '/')
import pefile, capstone, re, bisect, sys, collections
R=(_REPO + '_r2')
pe=pefile.PE('C:/Games/Runaway 2 - The Dream of the Turtle/Runaway2.exe'); b=pe.OPTIONAL_HEADER.ImageBase
lo,hi=0x401000,0x5d0000
code=pe.get_data(lo-b,hi-lo)
dec=open(R+'/data/pid/decomp.c',encoding='latin1').read()+open(R+'/data/pid/decomp_labs.c',encoding='latin1').read()
fa=sorted({int(m.group(1),16) for m in re.finditer(r'(?m)^// ==== FUN_([0-9a-f]{8}) @',dec)})
decl={}
for m in re.finditer(r'(?ms)^([A-Za-z_][^\n(]*?)\s*(?:__(?:cdecl|stdcall|fastcall|thiscall)\s*)?\n?(FUN_[0-9a-f]{8})\(([^)]*)\)\s*\n\s*\{',dec):
    p=m.group(3).strip(); decl[int(m.group(2)[4:],16)]=0 if p in('','void') else len(p.split(','))
md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32); md.detail=True
ins=[]      # function by function (a linear sweep over the whole section loses sync after jump tables and data)
starts=[x for x in fa if lo<=x<hi]+[hi]
for x0,x1 in zip(starts,starts[1:]):
    ins+=list(md.disasm(code[x0-lo:x1-lo],x0))
usage=collections.defaultdict(list)   # target -> [(callsite, nargs)]
for k,i in enumerate(ins):
    if i.mnemonic=='call' and i.operands[0].type==capstone.x86.X86_OP_IMM:
        t=i.operands[0].imm; n=None
        if k+1<len(ins) and ins[k+1].mnemonic=='add' and ins[k+1].op_str.startswith('esp, ') :
            try: n=int(ins[k+1].op_str.split(', ')[1],16)//4
            except: pass
        if n is not None: usage[t].append((i.address,n))
        if n is None:      # the compiler may delay the stack clean-up: count the pushes right before the call instead
            q = k - 1; n2 = 0
            while q >= 0 and ins[q].mnemonic == 'push' and k - q < 14:
                n2 += 1; q -= 1
            if n2 and decl.get(t) == 0: usage[t].append((i.address, n2))      # only for functions the decompiler shows without any parameter
# a callee with an ebp frame that never reads [ebp+8...] takes no stack argument whatever the call sites push
byaddr={}
for k_ in ins: byaddr[k_.address]=k_
def reads_args(t):
    k_ = t; seen = 0
    frame = False; arg = False
    for x in [i_ for i_ in ins if t <= i_.address < t + 0x800][:400]:
        if x.mnemonic == 'mov' and x.op_str == 'ebp, esp': frame = True
        for op in x.operands:
            if op.type == capstone.x86.X86_OP_MEM and op.mem.base == capstone.x86.X86_REG_EBP and op.mem.disp >= 8: arg = True
        if x.mnemonic == 'ret' and seen > 3: break
        seen += 1
    return arg or not frame
var=set()
for t,l in usage.items():
    if t not in decl: continue
    d=decl[t]
    if any(n>d for a,n in l) and reads_args(t): var.add(t)
callers=set()
for t in var:
    for a,n in usage[t]:
        if n>decl[t]:
            j=bisect.bisect_right(fa,a)-1; callers.add(fa[j])
print('variadic-like targets',len(var),[hex(x) for x in sorted(var)][:20])
print('callers',len(callers))
open(R+'/build/varargs_callers.txt','w').write('\n'.join('FUN_%08x'%a for a in sorted(callers))+'\n')
open(R+'/build/varargs_targets.txt','w').write('\n'.join('FUN_%08x'%a for a in sorted(var))+'\n')
