"""Find the rectangles passed BY VALUE to the Bink loops (FUN_0043aa20 / 0043a840 / 0043ac00) at every call site of the original exe: the decompiler lost them.
Straight-line backward symbolic scan: values are ('imm', v), ('mem', addr), ('reg', name) (a register not set in the window).  Output: build/bink_sites.json"""
import os as _os; _REPO = _os.path.dirname(_os.path.dirname(_os.path.dirname(_os.path.abspath(__file__)))).replace(chr(92), '/')
import pefile, capstone, struct, json, sys
from capstone.x86 import *
pe = pefile.PE('C:/Games/Runaway - A Road Adventure/Runaway.exe'); base = pe.OPTIONAL_HEADER.ImageBase
sec = [s for s in pe.sections if s.Name.startswith(b'.text')][0]; data = sec.get_data(); va0 = base + sec.VirtualAddress
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32); md.detail = True
TARGETS = {0x43aa20: 15, 0x43a840: 15, 0x43ac00: 15}
def sites():
    for tgt in TARGETS:
        for i in range(len(data) - 5):
            if data[i] == 0xE8 and va0 + i + 5 + struct.unpack('<i', data[i + 1:i + 5])[0] == tgt: yield tgt, va0 + i, i
def regname(i, r): return i.reg_name(r)
def analyse(tgt, a, i):
    # decode a window ending at the call, starting at an instruction boundary far enough back: try several starts, keep one whose decode ends exactly at the call
    best = None
    for back in range(400, 20, -1):
        ins = list(md.disasm(data[i - back:i], a - back))
        if ins and ins[-1].address + ins[-1].size == a: best = ins; break
    if not best: return None
    ins = best[-80:]
    # forward simulate from the window start with symbolic esp offsets
    esp = 0; regs = {}; mem = {}   # mem keyed by esp-relative offset at write time (absolute = delta from window start esp)
    def val(op):
        if op.type == X86_OP_IMM: return ('imm', op.imm & 0xffffffff)
        if op.type == X86_OP_REG:
            n = regname(ins[0], op.reg); return regs.get(n, ('reg', n))
        if op.type == X86_OP_MEM:
            m = op.mem
            if m.base == 0 and m.index == 0: return ('mem', m.disp & 0xffffffff)
            return ('?', 'mem')
        return ('?', '?')
    for x in ins:
        m = x.mnemonic; ops = x.operands
        if m == 'push': mem[esp - 4] = val(ops[0]); esp -= 4
        elif m == 'sub' and ops[0].type == X86_OP_REG and regname(x, ops[0].reg) == 'esp': esp -= ops[1].imm
        elif m == 'add' and ops[0].type == X86_OP_REG and regname(x, ops[0].reg) == 'esp': esp += ops[1].imm
        elif m == 'mov' or m == 'lea':
            d = ops[0]
            if d.type == X86_OP_REG:
                n = regname(x, d.reg)
                if m == 'lea' and ops[1].type == X86_OP_MEM and regname(x, ops[1].mem.base) == 'esp' if ops[1].type == X86_OP_MEM and ops[1].mem.base else False: regs[n] = ('esp', esp + ops[1].mem.disp)
                elif m == 'mov' and ops[1].type == X86_OP_REG and regname(x, ops[1].reg) == 'esp': regs[n] = ('esp', esp)
                else: regs[n] = val(ops[1])
            elif d.type == X86_OP_MEM:
                b = regname(x, d.mem.base) if d.mem.base else None
                if b == 'esp': mem[esp + d.mem.disp] = val(ops[1])
                elif b in regs and regs[b][0] == 'esp': mem[regs[b][1] + d.mem.disp] = val(ops[1])
        elif m == 'xor' and ops[0].type == X86_OP_REG and ops[1].type == X86_OP_REG and ops[0].reg == ops[1].reg: regs[regname(x, ops[0].reg)] = ('imm', 0)
    args = [mem.get(esp + 4 * k, ('?', 'none')) for k in range(15)]
    return args
out = {}
for tgt, a, i in sites():
    r = analyse(tgt, a, i)
    out['%x' % a] = {'callee': '%x' % tgt, 'args': r}
json.dump(out, open((_REPO + '/build/bink_sites.json'), 'w'), indent=0)
n_imm = sum(1 for v in out.values() if v['args'] and all(x[0] in ('imm', 'mem') for x in v['args'][7:15]))
print(len(out), 'sites;', n_imm, 'with all 8 rect words known (imm or global)')
for k in list(out)[:3]: print(k, out[k])
