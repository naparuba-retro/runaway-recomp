"""Audit of global variable types against the original machine code: movsx/movzx on a fixed address says signed/unsigned; also the
width of accesses. Prints globals declared with the opposite signedness (or a different width) than the code uses."""
import re, sys, collections
from capstone import *
import pefile
pe = pefile.PE(r'C:\Games\Runaway - A Road Adventure\Runaway.exe')
decl = {}
for l in open('build/globals.h', encoding='latin1'):
    m = re.match(r'#define DAT_([0-9a-f]{8}) \(\*\((?:volatile )?([a-z0-9_ ]+)\*\)0x', l)
    if m: decl[int(m.group(1), 16)] = m.group(2).strip()
W = {'byte': 1, 'char': 1, 'undefined1': 1, 'ushort': 2, 'short': 2, 'undefined2': 2, 'int': 4, 'uint': 4, 'undefined4': 4, 'ulong': 4, 'long': 4}
SG = {'char': 's', 'short': 's', 'int': 's', 'long': 's', 'byte': 'u', 'ushort': 'u', 'uint': 'u', 'ulong': 'u'}
use = collections.defaultdict(lambda: collections.Counter())
md = Cs(CS_ARCH_X86, CS_MODE_32); md.detail = True; md.skipdata = True
base = 0x400000
SJ = {'jl', 'jle', 'jg', 'jge', 'js', 'jns'}; UJ = {'jb', 'jbe', 'ja', 'jae', 'jnb', 'jnbe', 'jna', 'jnae', 'jc', 'jnc'}
def regfam(r):
    r = r.lower()
    for fam in (('eax', 'ax', 'ah', 'al'), ('ebx', 'bx', 'bh', 'bl'), ('ecx', 'cx', 'ch', 'cl'), ('edx', 'dx', 'dh', 'dl'), ('esi', 'si'), ('edi', 'di')):
        if r in fam: return fam[0]
    return r
ins = []
for sec in pe.sections:
    if not sec.Name.startswith(b'.text'): continue
    data = sec.get_data(); va = base + sec.VirtualAddress
    ins = [x for x in md.disasm(data, va) if x.mnemonic != '.byte']
    for n, i in enumerate(ins):
        for op in i.operands:
            if op.type == 3 and op.mem.base == 0 and op.mem.index == 0 and op.mem.disp >= 0x5c0000:
                a = op.mem.disp & 0xffffffff
                if i.mnemonic == 'movsx': use[a]['s%d' % op.size] += 1
                elif i.mnemonic == 'movzx': use[a]['u%d' % op.size] += 1
                else:
                    use[a]['w%d' % op.size] += 1
                    if op.size in (1, 2) and i.mnemonic == 'mov' and i.operands[0].type == 3 and i.operands[1].type == 1:      # a store of a register that was just tested
                        fam = regfam(i.reg_name(i.operands[1].reg)); t = None
                        for q in range(max(0, n - 6), min(len(ins), n + 6)):
                            if ins[q].mnemonic in ('cmp', 'test') and any(x.type == 1 and regfam(ins[q].reg_name(x.reg)) == fam for x in ins[q].operands): t = q
                        if t is not None:
                            for k in ins[t + 1:t + 6]:
                                if k.mnemonic in SJ: use[a]['s%d' % op.size] += 1; break
                                if k.mnemonic in UJ: use[a]['u%d' % op.size] += 1; break
                    # flow: a narrow load into a register, then a signed / unsigned use before the register is overwritten
                    if op.size in (1, 2) and i.mnemonic == 'mov' and i.operands[0].type == 1 and i.operands[1].type == 3:
                        fam = regfam(i.op_str.split(',')[0].strip())
                        for j in ins[n + 1:n + 9]:
                            ops = [x for x in j.operands]
                            names = [regfam(j.reg_name(x.reg)) for x in ops if x.type == 1]
                            if j.mnemonic == 'movsx' and len(ops) > 1 and ops[1].type == 1 and regfam(j.reg_name(ops[1].reg)) == fam: use[a]['s%d' % op.size] += 1; break
                            if j.mnemonic == 'movzx' and len(ops) > 1 and ops[1].type == 1 and regfam(j.reg_name(ops[1].reg)) == fam: use[a]['u%d' % op.size] += 1; break
                            if j.mnemonic in ('cmp', 'test') and fam in names:
                                for k in ins[ins.index(j) + 1:ins.index(j) + 3] if False else ins[n + 1:n + 12]:
                                    if k.address > j.address and k.mnemonic in SJ: use[a]['s%d' % op.size] += 1; break
                                    if k.address > j.address and k.mnemonic in UJ: use[a]['u%d' % op.size] += 1; break
                                    if k.address > j.address and not k.mnemonic.startswith('j') and k.mnemonic not in ('mov',): break
                                break
                            if j.mnemonic in ('mov', 'xor', 'lea', 'pop') and ops and ops[0].type == 1 and regfam(j.reg_name(ops[0].reg)) == fam: break
                            if j.mnemonic in ('ret', 'call', 'jmp'): break
bad = []
for a, c in sorted(use.items()):
    d = decl.get(a)
    if not d: continue
    w = W.get(d); s = SG.get(d)
    ms = sum(v for k, v in c.items() if k[0] == 's'); mu = sum(v for k, v in c.items() if k[0] == 'u')
    if s == 'u' and ms and not mu: bad.append((a, d, 'signed use movsx x%d' % ms, dict(c)))
    elif s == 's' and mu and not ms: bad.append((a, d, 'unsigned use movzx x%d' % mu, dict(c)))
for b in bad: print('%08x declared %-8s %s %s' % b)
print(len(bad), 'suspect globals of', len(use))
