"""Static recompiler: the game's x86 machine code -> C.  Every function of the executable becomes `static void f_<address>(Cpu* c)`; registers and flags are C
variables, memory is the process memory (the loader maps the data of the executable at its usual address), the stack is a buffer of our own.  Nothing of the
original code is ever executed: the runtime (lift/runtime.c) even makes the original code section non-executable.

    python -I lift/translate.py <game exe> <out dir>
"""
import os, sys, collections, bisect
import capstone, pefile
from capstone import x86 as X

exe, outdir = sys.argv[1], sys.argv[2]
os.makedirs(outdir, exist_ok=True)
pe = pefile.PE(exe)
BASE = pe.OPTIONAL_HEADER.ImageBase
sec = {s.Name.rstrip(b'\0').decode(): s for s in pe.sections}
T = sec['.text']
TLO = BASE + T.VirtualAddress
CODE = T.get_data()[:T.Misc_VirtualSize]
THI = TLO + len(CODE)
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
md.detail = True


def intext(a):
    return TLO <= a < THI


relocs = set()
for b in pe.DIRECTORY_ENTRY_BASERELOC:
    for e in b.entries:
        if e.type == 3:
            relocs.add(BASE + e.rva)


def dword(a):
    return int.from_bytes(pe.get_data(a - BASE, 4), 'little')


cache = {}


def decode(a):
    if a not in cache:
        cache[a] = next(md.disasm(CODE[a - TLO:a - TLO + 16], a, 1), None)
    return cache[a]


def jump_table(i):
    """jmp [reg*4 + table]: the addresses in the table (they are relocated dwords pointing into the code)"""
    if i.mnemonic != 'jmp' or i.operands[0].type != X.X86_OP_MEM:
        return None
    m = i.operands[0].mem
    if m.scale != 4 or not m.index or not intext(m.disp & 0xffffffff):
        return None
    t = m.disp & 0xffffffff
    if t not in relocs and t + 4 in relocs:      # indexed from 1 (memcpy)
        t += 4
    out = []
    while t in relocs and intext(dword(t)):
        out.append(dword(t))
        t += 4
    return out


# ------------------------------------------------------------------ function discovery
# RATOF.exe keeps many pointers into the code inside the code section (switch tables): taking them all as functions reads data as code.  Seeds are the entry, the
# pointers held by the data sections, call targets and code addresses used as immediates; a candidate that runs into bytes no compiler emits is rejected.
JUNK = set('outsb outsd outsw insb insd insw arpl in out bound lds les salc aas aaa daa das aam aad xlatb sti cli iretd into int1 retf lcall ljmp fbld'.split())


def walk(e, known):
    seen, todo, calls, imms = {}, [e], set(), set()
    while todo:
        a = todo.pop()
        while intext(a) and a not in seen:
            i = decode(a)
            if i is None or i.mnemonic.split()[-1] in JUNK:
                return None
            seen[a] = i
            m = i.mnemonic
            op = i.operands[0] if i.operands else None
            if m == 'call' and op.type == X.X86_OP_IMM:
                calls.add(op.imm)
            if m in ('mov', 'push'):
                last = i.operands[-1]
                if last.type == X.X86_OP_IMM and intext(last.imm & 0xffffffff) and any(a + k in relocs for k in range(1, i.size - 3)):
                    imms.add(last.imm & 0xffffffff)
            if m == 'jmp':
                if op.type == X.X86_OP_IMM:
                    if op.imm not in known:
                        todo.append(op.imm)
                else:
                    todo.extend(jump_table(i) or ())
                break
            if m[0] == 'j' or m.startswith('loop'):
                todo.append(op.imm)
            if m in ('ret', 'int3', 'hlt', 'ud2'):
                break
            a += i.size
    return seen, calls, imms


def scan(entry, entries):
    """the instructions reachable from entry without going through another function's entry"""
    seen = {}
    todo = [entry]
    calls = set()
    datarefs = set()
    codeimm = set()
    while todo:
        a = todo.pop()
        while True:
            if a in seen or not intext(a) or (a != entry and a in entries):
                break
            i = decode(a)
            if i is None:
                break
            seen[a] = i
            m = i.mnemonic
            for k, op in enumerate(i.operands):
                if op.type == X.X86_OP_MEM and intext(op.mem.disp & 0xffffffff):
                    datarefs.add(op.mem.disp & 0xffffffff)
                if op.type == X.X86_OP_IMM and intext(op.imm & 0xffffffff) and i.group(1) is False and not m.startswith('j'):
                    for off in range(1, i.size - 3):
                        if a + off in relocs and dword(a + off) == op.imm & 0xffffffff:
                            codeimm.add(op.imm & 0xffffffff)
            if m == 'call':
                if i.operands[0].type == X.X86_OP_IMM:
                    calls.add(i.operands[0].imm)
            elif m == 'jmp':
                if i.operands[0].type == X.X86_OP_IMM:
                    todo.append(i.operands[0].imm)
                else:
                    jt = jump_table(i)
                    if jt:
                        todo.extend(jt)
                break
            elif m[0] == 'j' or m.startswith('loop'):
                todo.append(i.operands[0].imm)
            elif m in ('ret', 'int3', 'retf', 'hlt', 'ud2'):
                break
            a += i.size
    return seen, calls, datarefs, codeimm


entry = BASE + pe.OPTIONAL_HEADER.AddressOfEntryPoint
found, rejected, allins = {}, set(), {}


def grow(seeds, known):
    todo = set(seeds)
    while todo:
        new = set()
        for e in sorted(todo):
            r = walk(e, known)
            if not r or not r[0]:
                rejected.add(e)
                continue
            found[e] = r[0]
            allins.update(r[0])
            new |= {x for x in r[1] if intext(x)}
            new |= {x for x in r[2] if x not in allins}
        known.update(new)
        todo = new - set(found) - rejected


known = {entry}
grow([entry], known)
grow([dword(r) for r in relocs if not intext(r) and intext(dword(r))], known)
covered = set()
for i in allins.values():
    covered.update(range(i.address, i.address + i.size))
# functions nothing refers to (the linker kept them): translated too, so that no reachable one is missed
o = CODE.find(b'\x55\x8b\xec')
while o >= 0:
    a = TLO + o
    if a not in covered:
        grow([a], known)
        for f in list(found.get(a, {}).values()):
            covered.update(range(f.address, f.address + f.size))
    o = CODE.find(b'\x55\x8b\xec', o + 1)
# code pointed to from inside the code section that no decoded switch explains (memcpy and friends index their tables with a shift): a function of its own
switched = set()
for i in allins.values():
    switched.update(jump_table(i) or ())
entries = set(found)


# ------------------------------------------------------------------ functions with a try block (see eh.c)
THROW = 0x0069ef7e      # _CxxThrowException: replaced by the runtime's own


def rdata(a):
    return int.from_bytes(pe.get_data(a - BASE, 4), 'little')


def funcinfo(thunk):
    b = pe.get_data(thunk - BASE, 64)
    for i in range(56):
        if b[i] == 0xb8 and b[i + 5] == 0xe9:
            fi = int.from_bytes(b[i + 1:i + 5], 'little')
            if 0 < fi - BASE < pe.OPTIONAL_HEADER.SizeOfImage and rdata(fi) >> 4 == 0x1993052:
                return fi
    return 0


trys = {}      # function -> addresses where it goes on after a catch block
for e in sorted(found):
    if CODE[e - TLO:e - TLO + 6] != bytes.fromhex('558bec6aff68'):
        continue
    fi = funcinfo(dword(e + 6))
    if not fi or not rdata(fi + 12):
        continue
    conts = set()
    for k in range(rdata(fi + 12)):
        t = rdata(fi + 16) + 20 * k
        for j in range(rdata(t + 12)):
            h = rdata(rdata(t + 16) + 16 * j + 12)
            r = walk(h, known)
            if not r:
                sys.exit('catch block %08x cannot be read' % h)
            entries.add(h)
            ins = r[0]
            got = {i.operands[1].imm for a, i in ins.items() if i.mnemonic == 'mov' and i.op_str.startswith('eax, 0x') and intext(i.operands[1].imm)
                   and a + i.size in ins and ins[a + i.size].mnemonic == 'ret'}
            if not got:
                sys.exit('catch block %08x: no continuation found' % h)
            conts |= got
    trys[e] = conts
allconts = set().union(*trys.values()) if trys else set()
entries -= allconts
print('functions with try blocks', len(trys), 'catch continuations', len(allconts))
odd = {dword(r) for r in relocs if intext(r) and intext(dword(r))}
odd = {a for a in odd if a in allins and a not in switched and a not in entries and a not in allconts}
CRT = 0x69d000      # the C library starts about here: its hand-written copy loops are the ones that need this
# tables indexed backwards or from a base that is not the first slot (memcpy, memset, memmove): the slots around the base are reachable too
for i in list(allins.values()):
    if i.address >= CRT and i.mnemonic == 'jmp' and i.operands[0].type == X.X86_OP_MEM and i.operands[0].mem.scale == 4 and intext(i.operands[0].mem.disp & 0xffffffff):
        t = i.operands[0].mem.disp & 0xffffffff
        ahead = set(jump_table(i) or ())
        for slot in range(t - 40, t + 40, 4):
            if slot in relocs and intext(dword(slot)) and dword(slot) not in ahead and dword(slot) not in entries and dword(slot) not in allconts and walk(dword(slot), known):
                odd.add(dword(slot))
print('odd code pointers', len(odd))
funcs = {}
for e in sorted(entries):
    s = scan(e, entries)[0]
    if s:
        funcs[e] = s
entries = set(funcs)
for e in sorted(odd):
    s = scan(e, entries)[0]
    if s:
        funcs[e] = s
entries = set(funcs)

for e, conts in trys.items():
    for a in conts:
        funcs[e] = dict(funcs[e])
        funcs[e].update(scan(a, entries)[0])


# ------------------------------------------------------------------ operands
R32 = ['eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi']
R16 = {'ax': 'eax', 'cx': 'ecx', 'dx': 'edx', 'bx': 'ebx', 'sp': 'esp', 'bp': 'ebp', 'si': 'esi', 'di': 'edi'}
R8L = {'al': 'eax', 'cl': 'ecx', 'dl': 'edx', 'bl': 'ebx'}
R8H = {'ah': 'eax', 'ch': 'ecx', 'dh': 'edx', 'bh': 'ebx'}
BITS = {1: 8, 2: 16, 4: 32, 8: 64}
UT = {1: 'u8', 2: 'u16', 4: 'u32', 8: 'u64'}
ST = {1: 's8', 2: 's16', 4: 's32', 8: 's64'}


class Unsupported(Exception):
    pass


def rname(i, r):
    return i.reg_name(r)


def rd_reg(n):
    if n in R32:
        return n
    if n in R16:
        return '((u16)%s)' % R16[n]
    if n in R8L:
        return '((u8)%s)' % R8L[n]
    if n in R8H:
        return '((u8)(%s >> 8))' % R8H[n]
    if n in ('cs', 'ds', 'es', 'ss', 'fs', 'gs'):
        return '0x23u'
    raise Unsupported('register ' + n)


def wr_reg(n, v):
    if n in R32:
        return '%s = %s;' % (n, v)
    if n in R16:
        r = R16[n]
        return '%s = (%s & 0xffff0000u) | (u16)(%s);' % (r, r, v)
    if n in R8L:
        r = R8L[n]
        return '%s = (%s & 0xffffff00u) | (u8)(%s);' % (r, r, v)
    if n in R8H:
        r = R8H[n]
        return '%s = (%s & 0xffff00ffu) | ((u32)(u8)(%s) << 8);' % (r, r, v)
    raise Unsupported('register ' + n)


def ea(i, op):
    m = op.mem
    p = []
    if m.base:
        p.append(rname(i, m.base))
    if m.index:
        p.append('%s * %d' % (rname(i, m.index), m.scale) if m.scale != 1 else rname(i, m.index))
    if m.disp or not p:
        p.append('0x%xu' % (m.disp & 0xffffffff))
    s = ' + '.join(p)
    if m.segment and rname(i, m.segment) == 'fs':
        s = 'FS(%s)' % s
    elif m.segment and rname(i, m.segment) == 'gs':
        raise Unsupported('gs')
    return '(u32)(%s)' % s


def rd(i, k, size=None):
    op = i.operands[k]
    size = size or op.size
    if op.type == X.X86_OP_REG:
        return rd_reg(rname(i, op.reg))
    if op.type == X.X86_OP_IMM:
        return '0x%xu' % (op.imm & ((1 << (8 * size)) - 1))
    return 'M%d(%s)' % (BITS[size], ea(i, op))


def wr(i, k, v):
    op = i.operands[k]
    if op.type == X.X86_OP_REG:
        return wr_reg(rname(i, op.reg), v)
    return 'M%d(%s) = (%s)(%s);' % (BITS[op.size], ea(i, op), UT[op.size], v)


CC = {'o': 'of', 'no': '!of', 'b': 'cf', 'ae': '!cf', 'e': 'zf', 'ne': '!zf', 'be': '(cf | zf)', 'a': '!(cf | zf)', 's': 'sf', 'ns': '!sf',
      'p': 'pf', 'np': '!pf', 'l': '(sf != of)', 'ge': '(sf == of)', 'le': '(zf | (sf != of))', 'g': '!(zf | (sf != of))'}


def zsp(bits):
    return 'zf = r == 0; sf = (r >> %d) & 1; pf = PARITY(r);' % (bits - 1)


def sync_out():
    return 'OUT;'


def direct_call(target):
    if target in entries:
        return 'f_%08x(c);' % target
    return 'lift_icall(c, 0x%08xu);' % target


# ------------------------------------------------------------------ x87
def fmem(i, k, integer):
    op = i.operands[k]
    a = ea(i, op)
    if integer:
        return {2: '(double)(s16)M16(%s)', 4: '(double)(s32)M32(%s)', 8: '(double)(s64)M64(%s)'}[op.size] % a
    if op.size == 10:
        return 'x87_load80(%s)' % a
    return {4: '(double)MF(%s)', 8: 'MD(%s)'}[op.size] % a


def streg(i, op):
    n = rname(i, op.reg)
    if n == 'st(0)' or n == 'st':
        return 0
    return int(n[3])


def fpu(i):
    m = i.mnemonic
    ops = i.operands
    S = lambda k: 'ST(%d)' % k
    if m == 'fld':
        if ops[0].type == X.X86_OP_MEM:
            return 'FPUSH(%s);' % fmem(i, 0, False)
        return '{ double v = ST(%d); FPUSH(v); }' % streg(i, ops[0])
    if m == 'fild':
        return 'FPUSH(%s);' % fmem(i, 0, True)
    if m in ('fld1', 'fldz', 'fldpi', 'fldl2e', 'fldl2t', 'fldlg2', 'fldln2'):
        v = {'fld1': '1.0', 'fldz': '0.0', 'fldpi': '3.14159265358979323846', 'fldl2e': '1.44269504088896340736', 'fldl2t': '3.32192809488736234787',
             'fldlg2': '0.30102999566398119521', 'fldln2': '0.69314718055994530942'}[m]
        return 'FPUSH(%s);' % v
    if m in ('fst', 'fstp'):
        pop = ' FPOP();' if m == 'fstp' else ''
        op = ops[0]
        if op.type == X.X86_OP_REG:
            return 'ST(%d) = ST(0);%s' % (streg(i, op), pop)
        a = ea(i, op)
        if op.size == 4:
            return 'MF(%s) = (float)ST(0);%s' % (a, pop)
        if op.size == 8:
            return 'MD(%s) = ST(0);%s' % (a, pop)
        return 'x87_store80(%s, ST(0));%s' % (a, pop)
    if m in ('fist', 'fistp', 'fisttp'):
        op = ops[0]
        v = 'x87_fit(%s, %d)' % ('x87_int(c, ST(0))' if m != 'fisttp' else 'x87_trunc(ST(0))', op.size)
        return 'M%d(%s) = (%s)%s;%s' % (BITS[op.size], ea(i, op), UT[op.size], v, '' if m == 'fist' else ' FPOP();')
    base = m
    integer = False
    for p in ('fiadd', 'fisubr', 'fisub', 'fimul', 'fidivr', 'fidiv', 'ficompp', 'ficomp', 'ficom'):
        if m == p:
            base = 'f' + m[2:]
            integer = True
    pop = False
    if base in ('faddp', 'fsubp', 'fsubrp', 'fmulp', 'fdivp', 'fdivrp'):
        base = base[:-1]
        pop = True
    if base in ('fadd', 'fsub', 'fsubr', 'fmul', 'fdiv', 'fdivr'):
        sym = {'fadd': '+', 'fsub': '-', 'fsubr': '-', 'fmul': '*', 'fdiv': '/', 'fdivr': '/'}[base]
        rev = base.endswith('r')
        if len(ops) == 1 and ops[0].type == X.X86_OP_MEM:
            d, s = 'ST(0)', fmem(i, 0, integer)
        elif len(ops) == 2:
            d, s = S(streg(i, ops[0])), S(streg(i, ops[1]))
        elif len(ops) == 1:
            if pop:
                d, s = S(streg(i, ops[0])), 'ST(0)'
            else:
                d, s = 'ST(0)', S(streg(i, ops[0]))
        else:
            d, s = 'ST(1)', 'ST(0)'
        e = '%s %s %s' % ((s, sym, d) if rev else (d, sym, s))
        return '%s = %s;%s' % (d, e, ' FPOP();' if pop else '')
    if base in ('fcom', 'fcomp', 'fcompp', 'fucom', 'fucomp', 'fucompp', 'ftst'):
        if base == 'ftst':
            s = '0.0'
        elif ops and ops[0].type == X.X86_OP_MEM:
            s = fmem(i, 0, integer)
        elif ops:
            s = S(streg(i, ops[-1]))
        else:
            s = 'ST(1)'
        pops = 2 if base.endswith('pp') else 1 if base.endswith('p') else 0
        return 'x87_cmp(c, ST(0), %s);%s' % (s, ' FPOP();' * pops)
    if base in ('fcomi', 'fcomip', 'fucomi', 'fucomip', 'fcompi', 'fucompi'):
        s = S(streg(i, ops[-1]))
        t = '{ double a = ST(0), b = %s; int u = a != a || b != b; zf = u || a == b; pf = u; cf = u || a < b; of = sf = 0; }' % s
        return t + (' FPOP();' if base.endswith('p') or base.endswith('pi') else '')
    if m.startswith('fcmov'):
        cc = {'fcmovb': 'cf', 'fcmove': 'zf', 'fcmovbe': '(cf | zf)', 'fcmovu': 'pf', 'fcmovnb': '!cf', 'fcmovne': '!zf', 'fcmovnbe': '!(cf | zf)', 'fcmovnu': '!pf'}[m]
        return 'if (%s) ST(0) = ST(%d);' % (cc, streg(i, ops[-1]))
    simple = {
        'fchs': 'ST(0) = -ST(0);', 'fabs': 'ST(0) = fabs(ST(0));', 'fsqrt': 'ST(0) = sqrt(ST(0));', 'fsin': 'if (x87_trig_ok(c, ST(0))) ST(0) = sin(ST(0));', 'fcos': 'if (x87_trig_ok(c, ST(0))) ST(0) = cos(ST(0));',
        'fptan': 'if (x87_trig_ok(c, ST(0))) { ST(0) = tan(ST(0)); FPUSH(1.0); }', 'fpatan': 'ST(1) = atan2(ST(1), ST(0)); FPOP();', 'fyl2x': 'ST(1) = ST(1) * (log(ST(0)) / log(2.0)); FPOP();',
        'fyl2xp1': 'ST(1) = ST(1) * (log(ST(0) + 1.0) / log(2.0)); FPOP();', 'f2xm1': 'ST(0) = pow(2.0, ST(0)) - 1.0;', 'fscale': 'ST(0) = ldexp(ST(0), (int)ST(1));',
        'fprem': 'ST(0) = fmod(ST(0), ST(1)); c->fsw &= ~0x400;', 'fprem1': 'ST(0) = remainder(ST(0), ST(1)); c->fsw &= ~0x400;', 'frndint': 'ST(0) = x87_round(c, ST(0));',
        'fsincos': 'if (x87_trig_ok(c, ST(0))) { double v = ST(0); ST(0) = sin(v); FPUSH(cos(v)); }', 'fxam': 'x87_xam(c, ST(0));',
        'fninit': 'c->fdepth = 0; c->fcw = 0x27f; c->fsw = 0;', 'fnclex': 'c->fsw &= 0x7f00;', 'wait': '', 'fwait': '', 'fnop': '',
        'ffree': '', 'fincstp': 'c->ftop++;', 'fdecstp': 'c->ftop--;',
        'fxtract': '{ int e; double f = frexp(ST(0), &e); ST(0) = (double)(e - 1); FPUSH(f * 2.0); }',
    }
    if m in simple:
        return simple[m]
    if m == 'fxch':
        k = streg(i, ops[-1]) if ops else 1
        return '{ double v = ST(0); ST(0) = ST(%d); ST(%d) = v; }' % (k, k)
    if m == 'fnstsw':
        v = 'x87_status(c)'
        return wr(i, 0, v)
    if m == 'fnstcw':
        return wr(i, 0, 'c->fcw')
    if m == 'fldcw':
        return 'c->fcw = %s;' % rd(i, 0)
    raise Unsupported(m)


# ------------------------------------------------------------------ SSE2 (only what the C library of this executable uses)
def sse(i, m):
    ops = i.operands
    isx = lambda k: ops[k].type == X.X86_OP_REG and i.reg_name(ops[k].reg).startswith('xmm')
    xn = lambda k: 'c->x[%s]' % i.reg_name(ops[k].reg)[3]

    def q(k, h):
        if isx(k):
            return '%s.q[%d]' % (xn(k), h)
        return 'M64(%s + %d)' % (ea(i, ops[k]), 8 * h)

    def f(k, h):
        if isx(k):
            return '%s.f[%d]' % (xn(k), h)
        return 'MD(%s + %d)' % (ea(i, ops[k]), 8 * h)

    if m == 'stmxcsr':
        return 'M32(%s) = c->mxcsr;' % ea(i, ops[0])
    if m == 'ldmxcsr':
        return 'c->mxcsr = M32(%s);' % ea(i, ops[0])
    if m in ('movapd', 'movdqa', 'movdqu', 'movaps', 'movups', 'movupd'):
        return '{ u64 l = %s, h = %s; %s = l; %s = h; }' % (q(1, 0), q(1, 1), q(0, 0), q(0, 1))
    if m in ('movq', 'movsd'):
        if not isx(0):
            return '%s = %s;' % (q(0, 0), q(1, 0))
        if m == 'movsd' and isx(1):
            return '%s = %s;' % (q(0, 0), q(1, 0))
        return '{ u64 v = %s; %s = v; %s = 0; }' % (q(1, 0), q(0, 0), q(0, 1))
    if m == 'movlpd':
        return '%s = %s;' % (q(0, 0), q(1, 0))
    if m == 'movd':
        if isx(0):
            return '{ u32 v = %s; %s = v; %s = 0; }' % (rd(i, 1, 4), q(0, 0), q(0, 1))
        return wr(i, 0, '%s.d[0]' % xn(1))
    sym = {'add': '+', 'sub': '-', 'mul': '*', 'div': '/'}
    if m[:3] in sym and m[3:] in ('sd', 'pd'):
        return ' '.join('%s = %s %s %s;' % (f(0, h), f(0, h), sym[m[:3]], f(1, h)) for h in range(1 if m.endswith('sd') else 2))
    if m in ('andpd', 'orpd', 'xorpd', 'pand', 'por', 'pxor'):
        o = '&' if 'and' in m else '^' if 'xor' in m else '|'
        return ' '.join('%s = %s %s %s;' % (q(0, h), q(0, h), o, q(1, h)) for h in range(2))
    if m in ('psrlq', 'psllq'):
        n = '0x%xu' % ops[1].imm if ops[1].type == X.X86_OP_IMM else q(1, 0)
        o = '>>' if m == 'psrlq' else '<<'
        return '{ u64 n = %s; %s = n > 63 ? 0 : %s %s n; %s = n > 63 ? 0 : %s %s n; }' % (n, q(0, 0), q(0, 0), o, q(0, 1), q(0, 1), o)
    if m == 'psubd':
        src = lambda k: '%s.d[%d]' % (xn(1), k) if isx(1) else 'M32(%s + %d)' % (ea(i, ops[1]), 4 * k)
        return ' '.join('%s.d[%d] -= %s;' % (xn(0), k, src(k)) for k in range(4))
    if m in ('cmpeqpd', 'cmpltpd', 'cmplepd', 'cmpneqpd'):
        o = {'cmpeqpd': '==', 'cmpltpd': '<', 'cmplepd': '<=', 'cmpneqpd': '!='}[m]
        return ' '.join('%s = %s %s %s ? ~0ull : 0;' % (q(0, h), f(0, h), o, f(1, h)) for h in range(2))
    if m == 'pextrw':
        return wr(i, 0, '(u32)%s.w[%d]' % (xn(1), ops[2].imm & 7))
    if m in ('ucomisd', 'comisd'):
        return '{ double a = %s, b = %s; int u = a != a || b != b; zf = u || a == b; pf = u; cf = u || a < b; of = sf = 0; }' % (f(0, 0), f(1, 0))
    if m in ('cvttsd2si', 'cvtsd2si'):
        v = f(1, 0) if m == 'cvttsd2si' else 'nearbyint(%s)' % f(1, 0)
        return '{ double v = %s; %s }' % (v, wr(i, 0, '(v > -2147483649.0 && v < 2147483648.0) ? (u32)(s32)v : 0x80000000u'))
    if m == 'unpcklpd':
        return '%s = %s;' % (q(0, 1), q(1, 0))
    if m == 'unpckhpd':
        return '{ u64 l = %s, h = %s; %s = l; %s = h; }' % (q(0, 1), q(1, 1), q(0, 0), q(0, 1))
    raise Unsupported(m)


# ------------------------------------------------------------------ one instruction
def emit(i, fn):
    m = i.mnemonic
    ops = i.operands
    nxt = i.address + i.size
    pre = None
    if m.startswith(('rep ', 'repe ', 'repne ', 'repz ', 'repnz ', 'lock ', 'bnd ', 'notrack ')):
        pre, m = m.split(' ', 1)
    if m in ('movsb', 'movsw', 'movsd', 'stosb', 'stosw', 'stosd', 'lodsb', 'lodsw', 'lodsd', 'cmpsb', 'cmpsw', 'cmpsd', 'scasb', 'scasw', 'scasd') and \
            (not ops or i.opcode[0] in (0xa4, 0xa5, 0xa6, 0xa7, 0xaa, 0xab, 0xac, 0xad, 0xae, 0xaf)):
        sz = {'b': 1, 'w': 2, 'd': 4}[m[-1]]
        op = m[:-1]
        bits = BITS[sz]
        step = '(df ? (u32)-%d : %du)' % (sz, sz)
        acc = {1: '(u8)eax', 2: '(u16)eax', 4: 'eax'}[sz]
        if op == 'movs':
            one = 'M%d(edi) = M%d(esi); esi += %s; edi += %s;' % (bits, bits, step, step)
        elif op == 'stos':
            one = 'M%d(edi) = %s; edi += %s;' % (bits, acc, step)
        elif op == 'lods':
            one = '%s esi += %s;' % (wr_reg({1: 'al', 2: 'ax', 4: 'eax'}[sz], 'M%d(esi)' % bits), step)
        elif op == 'cmps':
            one = '{ u%d a = M%d(esi), b = M%d(edi); u%d r = (u%d)(a - b); cf = a < b; of = (((a ^ b) & (a ^ r)) >> %d) & 1; %s } esi += %s; edi += %s;' % (
                bits, bits, bits, bits, bits, bits - 1, zsp(bits), step, step)
        else:
            one = '{ u%d a = %s, b = M%d(edi); u%d r = (u%d)(a - b); cf = a < b; of = (((a ^ b) & (a ^ r)) >> %d) & 1; %s } edi += %s;' % (
                bits, acc, bits, bits, bits, bits - 1, zsp(bits), step)
        if not pre:
            return one
        if op in ('cmps', 'scas'):
            return 'while (ecx) { ecx--; %s if (%szf) break; }' % (one, '!' if pre in ('rep', 'repe') else '')
        return 'while (ecx) { ecx--; %s }' % one
    if 'xmm' in i.op_str or m in ('stmxcsr', 'ldmxcsr', 'cvttsd2si', 'cvtsd2si'):
        return sse(i, m)
    if m == 'mov':
        return wr(i, 0, rd(i, 1, ops[0].size))
    if m in ('movzx',):
        return wr(i, 0, '(u32)%s' % rd(i, 1))
    if m == 'movsx':
        return wr(i, 0, '(u32)(s32)(%s)%s' % (ST[ops[1].size], rd(i, 1)))
    if m == 'lea':
        a = ea(i, ops[1])
        return wr(i, 0, a)
    if m in ('add', 'adc', 'sub', 'sbb', 'cmp'):
        sz = ops[0].size
        b = BITS[sz]
        u = UT[sz]
        a_, b_ = rd(i, 0), rd(i, 1, sz)
        if m in ('add', 'adc'):
            carry = 'cf' if m == 'adc' else '0'
            s = '{ %s a = %s, b = %s; u64 w = (u64)a + b + %s; %s r = (%s)w; cf = (w >> %d) & 1; of = ((~(a ^ b) & (a ^ r)) >> %d) & 1; %s' % (u, a_, b_, carry, u, u, b, b - 1, zsp(b))
        else:
            borrow = 'cf' if m == 'sbb' else '0'
            s = '{ %s a = %s, b = %s; u64 w = (u64)a - b - %s; %s r = (%s)w; cf = (w >> 63) & 1; of = (((a ^ b) & (a ^ r)) >> %d) & 1; %s' % (u, a_, b_, borrow, u, u, b - 1, zsp(b))
        return s + (' }' if m == 'cmp' else ' %s }' % wr(i, 0, 'r'))
    if m in ('and', 'or', 'xor', 'test'):
        sz = ops[0].size
        b = BITS[sz]
        sym = {'and': '&', 'or': '|', 'xor': '^', 'test': '&'}[m]
        s = '{ %s r = (%s)(%s %s %s); cf = of = 0; %s' % (UT[sz], UT[sz], rd(i, 0), sym, rd(i, 1, sz), zsp(b))
        return s + (' }' if m == 'test' else ' %s }' % wr(i, 0, 'r'))
    if m in ('inc', 'dec'):
        sz = ops[0].size
        b = BITS[sz]
        u = UT[sz]
        of = 'of = r == (%s)0x%x;' % (u, 1 << (b - 1)) if m == 'inc' else 'of = r == (%s)0x%x;' % (u, (1 << (b - 1)) - 1)
        return '{ %s r = (%s)(%s %s 1); %s %s %s }' % (u, u, rd(i, 0), '+' if m == 'inc' else '-', of, zsp(b), wr(i, 0, 'r'))
    if m == 'neg':
        sz = ops[0].size
        b = BITS[sz]
        u = UT[sz]
        return '{ %s a = %s; %s r = (%s)(0 - a); cf = a != 0; of = a == (%s)0x%x; %s %s }' % (u, rd(i, 0), u, u, u, 1 << (b - 1), zsp(b), wr(i, 0, 'r'))
    if m == 'not':
        return wr(i, 0, '~%s' % rd(i, 0))
    if m in ('shl', 'sal', 'shr', 'sar', 'rol', 'ror', 'rcl', 'rcr'):
        sz = ops[0].size
        b = BITS[sz]
        u = UT[sz]
        n = rd(i, 1, 1) if len(ops) > 1 else '1'
        head = '{ u32 n = %s & 31; %s a = %s, r = a; if (n) {' % (n, u, rd(i, 0))
        if m in ('shl', 'sal'):
            body = 'r = (%s)((u64)a << n); cf = n <= %d ? (a >> (%d - n)) & 1 : 0; of = ((r >> %d) & 1) ^ cf; %s' % (u, b, b, b - 1, zsp(b))
        elif m == 'shr':
            body = 'r = (%s)((u64)a >> n); cf = (u32)((u64)a >> (n - 1)) & 1; of = (a >> %d) & 1; %s' % (u, b - 1, zsp(b))
        elif m == 'sar':
            body = 'r = (%s)((s64)(%s)a >> n); cf = (u32)((s64)(%s)a >> (n - 1)) & 1; of = 0; %s' % (u, ST[sz], ST[sz], zsp(b))
        elif m == 'rol':
            body = 'n %%= %d; if (n) r = (%s)((a << n) | (a >> (%d - n))); cf = r & 1; of = ((r >> %d) & 1) ^ cf;' % (b, u, b, b - 1)
        elif m == 'ror':
            body = 'n %%= %d; if (n) r = (%s)((a >> n) | (a << (%d - n))); cf = (r >> %d) & 1; of = cf ^ ((r >> %d) & 1);' % (b, u, b, b - 1, b - 2)
        elif m == 'rcl':
            body = 'for (n %%= %d; n; n--) { u32 o = (r >> %d) & 1; r = (%s)((r << 1) | cf); cf = o; } of = ((r >> %d) & 1) ^ cf;' % (b + 1, b - 1, u, b - 1)
        else:
            body = 'for (n %%= %d; n; n--) { u32 o = r & 1; r = (%s)((r >> 1) | ((%s)cf << %d)); cf = o; }' % (b + 1, u, u, b - 1)
        return head + ' ' + body + ' %s } }' % wr(i, 0, 'r')
    if m in ('shld', 'shrd'):
        sz = ops[0].size
        b = BITS[sz]
        u = UT[sz]
        if m == 'shld':
            body = 'r = (%s)((a << n) | (s >> (%d - n))); cf = (a >> (%d - n)) & 1;' % (u, b, b)
        else:
            body = 'r = (%s)((a >> n) | (s << (%d - n))); cf = (a >> (n - 1)) & 1;' % (u, b)
        return '{ u32 n = %s & 31; %s a = %s, s = %s, r = a; if (n) { %s %s %s } }' % (rd(i, 2, 1), u, rd(i, 0), rd(i, 1), body, zsp(b), wr(i, 0, 'r'))
    if m in ('mul', 'imul') and len(ops) == 1:
        sz = ops[0].size
        signed = m == 'imul'
        cast = ST[sz] if signed else UT[sz]
        wide = 's64' if signed else 'u64'
        acc = {1: '(u8)eax', 2: '(u16)eax', 4: 'eax'}[sz]
        s = '{ %s w = (%s)(%s)%s * (%s)(%s)%s; ' % (wide, wide, cast, acc, wide, cast, rd(i, 0))
        if sz == 1:
            s += wr_reg('ax', '(u16)w') + ' cf = of = (%s)w != (%s)(%s)w;' % (wide, wide, cast)
        elif sz == 2:
            s += wr_reg('ax', '(u16)w') + ' ' + wr_reg('dx', '(u16)((u64)w >> 16)') + ' cf = of = w != (%s)(%s)w;' % (wide, cast)
        else:
            s += 'eax = (u32)w; edx = (u32)((u64)w >> 32); cf = of = w != (%s)(%s)w;' % (wide, cast)
        return s + ' }'
    if m == 'imul':
        sz = ops[0].size
        a_ = rd(i, len(ops) - 2, sz)
        b_ = rd(i, len(ops) - 1, sz)
        return '{ s64 w = (s64)(%s)%s * (s64)(%s)%s; cf = of = w != (s64)(%s)w; %s }' % (ST[sz], a_, ST[sz], b_, ST[sz], wr(i, 0, '(%s)w' % UT[sz]))
    if m in ('div', 'idiv'):
        sz = ops[0].size
        signed = m == 'idiv'
        d = '(%s)%s' % (ST[sz] if signed else UT[sz], rd(i, 0))
        wide = 's64' if signed else 'u64'
        if sz == 4:
            return '{ %s n = (%s)(((u64)edx << 32) | eax); %s d = %s; eax = (u32)(n / d); edx = (u32)(n %% d); }' % (wide, wide, wide, d)
        if sz == 2:
            return '{ %s n = (%s)(%s)((edx << 16) | (u16)eax); %s d = %s; %s %s }' % (wide, wide, 's32' if signed else 'u32', wide, d, wr_reg('ax', '(u16)(n / d)'), wr_reg('dx', '(u16)(n % d)'))
        return '{ %s n = (%s)(%s)eax; %s d = %s; u8 q = (u8)(n / d), rm = (u8)(n %% d); %s %s }' % (wide, wide, 's16' if signed else 'u16', wide, d, wr_reg('al', 'q'), wr_reg('ah', 'rm'))
    if m == 'cdq':
        return 'edx = (u32)((s32)eax >> 31);'
    if m == 'cwde':
        return 'eax = (u32)(s32)(s16)eax;'
    if m == 'cbw':
        return wr_reg('ax', '(u16)(s16)(s8)eax')
    if m == 'cwd':
        return wr_reg('dx', '(u16)((s16)eax >> 15)')
    if m == 'xchg':
        u = UT[ops[0].size]
        return '{ %s a = %s, b = %s; %s %s }' % (u, rd(i, 0), rd(i, 1), wr(i, 0, 'b'), wr(i, 1, 'a'))
    if m == 'push':
        if ops[0].type == X.X86_OP_IMM:
            return '{ u32 v = 0x%xu; esp -= 4; M32(esp) = v; }' % (ops[0].imm & 0xffffffff)
        if ops[0].size == 2:
            return '{ u16 v = %s; esp -= 2; M16(esp) = v; }' % rd(i, 0)
        return '{ u32 v = %s; esp -= 4; M32(esp) = v; }' % rd(i, 0)
    if m == 'pop':
        sz = ops[0].size
        return '{ u%d v = M%d(esp); esp += %d; %s }' % (BITS[sz], BITS[sz], sz, wr(i, 0, 'v'))
    if m == 'pushal':
        return '{ u32 s = esp; esp -= 32; M32(esp+28) = eax; M32(esp+24) = ecx; M32(esp+20) = edx; M32(esp+16) = ebx; M32(esp+12) = s; M32(esp+8) = ebp; M32(esp+4) = esi; M32(esp) = edi; }'
    if m == 'popal':
        return 'edi = M32(esp); esi = M32(esp+4); ebp = M32(esp+8); ebx = M32(esp+16); edx = M32(esp+20); ecx = M32(esp+24); eax = M32(esp+28); esp += 32;'
    if m == 'pushfd':
        return 'esp -= 4; M32(esp) = 0x202u | cf | (pf << 2) | (zf << 6) | (sf << 7) | (df << 10) | (of << 11) | c->idflag;'
    if m == 'popfd':
        return '{ u32 v = M32(esp); esp += 4; cf = v & 1; pf = (v >> 2) & 1; zf = (v >> 6) & 1; sf = (v >> 7) & 1; df = (v >> 10) & 1; of = (v >> 11) & 1; c->idflag = v & 0x200000; }'
    if m == 'leave':
        return 'esp = ebp; ebp = M32(esp); esp += 4;'
    if m == 'ret':
        n = ops[0].imm if ops else 0
        return 'esp += %d; OUT; return;' % (4 + n)
    if m == 'call':
        if ops[0].type == X.X86_OP_IMM:
            t = ops[0].imm
            return 'esp -= 4; M32(esp) = 0x%xu; OUT; %s IN;' % (nxt, direct_call(t))
        return '{ u32 t = %s; esp -= 4; M32(esp) = 0x%xu; OUT; lift_icall(c, t); IN; }' % (rd(i, 0), nxt)
    if m == 'jmp':
        if ops[0].type == X.X86_OP_IMM:
            t = ops[0].imm
            if t in fn:
                return 'goto L_%08x;' % t
            return 'OUT; %s return;' % direct_call(t)
        jt = jump_table(i)
        t = rd(i, 0)
        if jt:
            cases = ''.join(' case 0x%xu: goto L_%08x;' % (a, a) for a in sorted(set(jt)) if a in fn)
            return '{ u32 t = %s; switch (t) {%s default: OUT; lift_icall(c, t); return; } }' % (t, cases)
        return '{ u32 t = %s; OUT; lift_icall(c, t); return; }' % t
    if m[0] == 'j' or m in ('loop', 'loope', 'loopne'):
        t = ops[0].imm
        if m == 'jecxz':
            cond = 'ecx == 0'
        elif m == 'jcxz':
            cond = '(u16)ecx == 0'
        elif m == 'loop':
            cond = '--ecx'
        elif m == 'loope':
            cond = '--ecx && zf'
        elif m == 'loopne':
            cond = '--ecx && !zf'
        else:
            cond = CC[m[1:]]
        if t in fn:
            return 'if (%s) goto L_%08x;' % (cond, t)
        return 'if (%s) { OUT; %s return; }' % (cond, direct_call(t))
    if m.startswith('set'):
        return wr(i, 0, CC[m[3:]])
    if m.startswith('cmov'):
        return 'if (%s) { %s }' % (CC[m[4:]], wr(i, 0, rd(i, 1)))
    if m in ('bt', 'bts', 'btr', 'btc'):
        sz = ops[0].size
        b = BITS[sz]
        u = UT[sz]
        if ops[0].type == X.X86_OP_MEM and ops[1].type == X.X86_OP_REG:
            a = '(u32)(%s + 4 * ((s32)%s >> 5))' % (ea(i, ops[0]), rd(i, 1))
            get, put = 'M32(%s)' % a, lambda v: 'M32(%s) = %s;' % (a, v)
            b, u = 32, 'u32'
        else:
            get, put = rd(i, 0), lambda v: wr(i, 0, v)
        s = '{ %s a = %s; u32 n = %s & %d; cf = (a >> n) & 1;' % (u, get, rd(i, 1, 1) if ops[1].type == X.X86_OP_IMM else rd(i, 1), b - 1)
        if m != 'bt':
            sym = {'bts': '| (1u << n)', 'btr': '& ~(1u << n)', 'btc': '^ (1u << n)'}[m]
            s += ' ' + put('(%s)(a %s)' % (u, sym))
        return s + ' }'
    if m in ('bsf', 'bsr'):
        return '{ u32 a = %s; unsigned long n; zf = a == 0; if (a) { _BitScan%s(&n, a); %s } }' % (rd(i, 1), 'Forward' if m == 'bsf' else 'Reverse', wr(i, 0, 'n'))
    if m == 'bswap':
        return wr(i, 0, '_byteswap_ulong(%s)' % rd(i, 0))
    if m == 'xadd':
        u = UT[ops[0].size]
        b = BITS[ops[0].size]
        return '{ %s a = %s, b = %s, r = (%s)(a + b); cf = r < a; of = ((~(a ^ b) & (a ^ r)) >> %d) & 1; %s %s %s }' % (u, rd(i, 0), rd(i, 1), u, b - 1, zsp(b), wr(i, 1, 'a'), wr(i, 0, 'r'))
    if m == 'cmpxchg':
        u = UT[ops[0].size]
        acc = {1: 'al', 2: 'ax', 4: 'eax'}[ops[0].size]
        return '{ %s d = %s; zf = d == %s; if (zf) { %s } else { %s } }' % (u, rd(i, 0), rd_reg(acc), wr(i, 0, rd(i, 1)), wr_reg(acc, 'd'))
    if m == 'clc':
        return 'cf = 0;'
    if m == 'stc':
        return 'cf = 1;'
    if m == 'cmc':
        return 'cf ^= 1;'
    if m == 'cld':
        return 'df = 0;'
    if m == 'std':
        return 'df = 1;'
    if m == 'sahf':
        return '{ u32 v = eax >> 8; cf = v & 1; pf = (v >> 2) & 1; zf = (v >> 6) & 1; sf = (v >> 7) & 1; }'
    if m == 'lahf':
        return wr_reg('ah', '2 | cf | (pf << 2) | (zf << 6) | (sf << 7)')
    if m in ('nop', 'pause', 'sfence', 'mfence', 'lfence', 'emms', 'femms'):
        return ''
    if m == 'cpuid':
        return '{ int v[4]; __cpuidex(v, eax, ecx); eax = v[0]; ebx = v[1]; ecx = v[2]; edx = v[3]; }'
    if m == 'rdtsc':
        return '{ u64 t = __rdtsc(); eax = (u32)t; edx = (u32)(t >> 32); }'
    if m in ('int3', 'int', 'hlt', 'ud2'):
        return 'lift_trap(0x%xu);' % i.address
    if m[0] == 'f' or m == 'wait':
        return fpu(i)
    raise Unsupported(m)


# ------------------------------------------------------------------ output
bad = collections.Counter()
badfn = set()


def function(e):
    body = funcs[e]
    addrs = sorted(body)
    labels = set()
    for a in addrs:
        i = body[a]
        if i.mnemonic[0] == 'j' or i.mnemonic.startswith('loop'):
            if i.operands[0].type == X.X86_OP_IMM:
                labels.add(i.operands[0].imm)
            else:
                labels |= set(jump_table(i) or ())
    for k, a in enumerate(addrs):      # a fall-through to an instruction that does not come next in the output needs a label
        i = body[a]
        nxt = a + i.size
        if i.mnemonic not in ('ret', 'jmp', 'int3', 'hlt', 'ud2') and (k + 1 >= len(addrs) or addrs[k + 1] != nxt) and nxt in body:
            labels.add(nxt)
    if e == THROW:
        return 'void f_%08x(Cpu* c) { lift_throw(c); }\n' % e
    if e in trys:
        labels |= trys[e]
        out = ['static void body_%08x(Cpu* c, u32 resume) {' % e, '    LOCALS;', '    lift_cov[%d] = 1;' % order.index(e)]
        out.append('    switch (resume) { case 0: break;%s default: lift_trap(resume); }' % ''.join(' case 0x%xu: goto L_%08x;' % (a, a) for a in sorted(trys[e])))
    else:
        out = ['void f_%08x(Cpu* c) {' % e, '    LOCALS;', '    lift_cov[%d] = 1;' % order.index(e)]
    if addrs[0] != e:
        out.append('    goto L_%08x;' % e)
        labels.add(e)
    for k, a in enumerate(addrs):
        i = body[a]
        try:
            code = emit(i, body)
        except (Unsupported, KeyError) as ex:
            bad['%s %s' % (i.mnemonic, ex)] += 1
            badfn.add(e)
            code = 'lift_trap(0x%xu);' % a
        lab = 'L_%08x: ' % a if a in labels else '    '
        out.append(lab + code + '  /* %s %s */' % (i.mnemonic, i.op_str.replace('*', 'x')))
        nxt = a + i.size
        if i.mnemonic not in ('ret', 'jmp', 'int3', 'hlt', 'ud2') and (k + 1 >= len(addrs) or addrs[k + 1] != nxt):
            if nxt in body:
                out.append('    goto L_%08x;' % nxt)
            elif nxt in entries:
                out.append('    OUT; f_%08x(c); return;' % nxt)
            else:
                out.append('    lift_trap(0x%xu); OUT; return;' % nxt)
    text = '\n'.join(out) + '\n    OUT;\n}\n'
    if e in trys:
        text += ('void f_%08x(Cpu* c) {\n    u32 node = c->esp - 16, resume = 0;\n    for (;;) {\n        __try { body_%08x(c, resume); return; }\n'
                 '        __except (lift_eh_filter(_exception_code(), (void*)_exception_info(), node)) { resume = lift_eh_catch(c); }\n    }\n}\n') % (e, e)
    return text


order = sorted(funcs)
NPART = 48
parts = [order[k::NPART] for k in range(NPART)]
decl = ''.join('void f_%08x(Cpu* c);\n' % e for e in order)
open(outdir + '/funcs.h', 'w').write(decl)
for k, part in enumerate(parts):
    with open(outdir + '/part%02d.c' % k, 'w') as f:
        f.write('#include "lift.h"\n#include "funcs.h"\n\n')
        for e in part:
            f.write(function(e) + '\n')
with open(outdir + '/table.c', 'w') as f:
    f.write('#include "lift.h"\n#include "funcs.h"\nconst Fn lift_table[] = {\n')
    f.write(''.join('{0x%08x, f_%08x},\n' % (e, e) for e in order))
    f.write('};\nu8 lift_cov[%d];\n' % len(order))
    imps = [(n.address, n.name.decode()) for d in pe.DIRECTORY_ENTRY_IMPORT for n in d.imports if n.name]
    f.write('typedef struct { u32 slot; const char* name; } Imp;\nconst Imp lift_imports[] = {\n' + ''.join('{0x%08xu, "%s"},\n' % x for x in imps) + '};\nconst int lift_import_count = %d;\n' % len(imps))
    f.write('const u8 lift_head[0x600] = {' + ','.join(str(b) for b in CODE[:0x600]) + '};\n')
    f.write('const int lift_count = %d;\nconst u32 lift_entry = 0x%08xu, lift_code_lo = 0x%08xu, lift_code_hi = 0x%08xu;\n' % (len(order), entry, TLO, THI))
print('functions', len(order), 'instructions', sum(len(f) for f in funcs.values()), 'unsupported', sum(bad.values()), 'in', len(badfn), 'functions')
for k, v in bad.most_common(40):
    print('  %5d %s' % (v, k))
