import os as _os; ROOT = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))).replace(chr(92), '/'); BUILD = ROOT + '/build'; DATA = ROOT + '/data'; GEN = ROOT + '/gen'; SRC = ROOT + '/src'; GAME = 'C:/Games/Runaway - A Road Adventure'
import pefile, sys, json, struct
from unicorn import *
from unicorn.x86_const import *
import capstone
EXE=GAME + '/Runaway.exe'
pe=pefile.PE(EXE); base=pe.OPTIONAL_HEADER.ImageBase; size=(pe.OPTIONAL_HEADER.SizeOfImage+0xfff)&~0xfff
md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32)
TABLE=0x9d4cc0; REC=0x195
def run(addr):
    mu=Uc(UC_ARCH_X86,UC_MODE_32)
    mu.mem_map(base,size)
    mu.mem_write(base,pe.header)
    for s in pe.sections:
        d=s.get_data()
        mu.mem_write(base+s.VirtualAddress,d)
    mu.mem_map(0x10000000,0x200000); sp=0x10100000
    mu.mem_map(0xDEAD0000,0x1000)
    mu.mem_write(sp,struct.pack('<I',0xDEAD0000)); mu.reg_write(UC_X86_REG_ESP,sp)
    cnt=[0]
    def hook(uc,a,sz,ud):
        cnt[0]+=1
        if a==0xDEAD0000: uc.emu_stop(); return
        if cnt[0]>30_000_000: uc.emu_stop(); return
        code=bytes(uc.mem_read(a,sz))
        if code[0]==0xE8 or (code[0]==0xFF and (code[1]>>3)&7 in (2,3)):
            uc.reg_write(UC_X86_REG_EAX,0)
            uc.reg_write(UC_X86_REG_EIP,a+sz)
    mu.hook_add(UC_HOOK_CODE,hook)
    try: mu.emu_start(addr,0xDEAD0000,timeout=60_000_000)
    except UcError as e: return None,str(e)
    data=bytes(mu.mem_read(TABLE,REC*80))
    return data,'ok'
if __name__=='__main__':
    out={}
    for a in open(DATA + '/namefuncs2.txt').read().split():
        d,st=run(int(a,16))
        if d is None: out[a]={'error':st}; continue
        objs={}
        for i in range(80):
            rec=d[i*REC:(i+1)*REC]
            sl=[rec[j*81:(j+1)*81].split(b'\0')[0].decode('latin1') for j in range(5)]
            if any(sl): objs[i]=sl
        out[a]={'status':st,'objects':objs}
    json.dump(out,open(DATA + '/object_names2_raw.json','w'),ensure_ascii=False,indent=1)
    print('funcs',len(out),'with objects',sum(1 for v in out.values() if v.get('objects')),'errors',sum(1 for v in out.values() if 'error' in v))
