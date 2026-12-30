"""Audit from the machine code: number of stack arguments a function really reads ([esp+N] with esp tracking, [ebp+N], ret N) against the
parameters the decompiler declared.  python -I tools/experiments/audit_args_asm.py  ->  lines 'FUN_x declared asm_args convention'"""
import os as _os; _REPO = _os.path.dirname(_os.path.dirname(_os.path.dirname(_os.path.abspath(__file__)))).replace(chr(92), '/')
import re, sys, capstone, pefile
GAME = 'C:/Games/Runaway - A Road Adventure'
pe = pefile.PE(GAME + '/Runaway.exe'); base = pe.OPTIONAL_HEADER.ImageBase
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32); md.detail = True
X = capstone.x86
txt = open((_REPO + '/build/native_all.inc'), encoding='latin1').read()
decl = {}
for m in re.finditer(r'(?m)^int (?:__stdcall )?(FUN_[0-9a-f]{8})\(([^)]*)\)(?!\s*;)', txt):
    p = m.group(2).strip(); decl.setdefault(m.group(1), (0 if p in ('', 'void') else p.count(',') + 1, '__cdecl'))
def args_of(a):
    """max argument index (1-based) read from the stack, following jumps within the function (not calls)"""
    seen = {}; todo = [(a, 0, False)]; mx = 0; retn = 0; steps = 0
    while todo and steps < 4000:
        pc, d, fp = todo.pop()
        while steps < 4000:
            if pc in seen: break
            seen[pc] = d; steps += 1
            try: code = pe.get_data(pc - base, 16)
            except Exception: break
            ins = next(md.disasm(code, pc), None)
            if not ins: break
            mn = ins.mnemonic
            for op in ins.operands:
                if op.type == X.X86_OP_MEM:
                    if op.mem.base == X.X86_REG_ESP and op.mem.index == 0:
                        off = op.mem.disp + d
                        if off >= 4: mx = max(mx, (off - 4) // 4 + 1)
                    elif op.mem.base == X.X86_REG_EBP and fp and op.mem.index == 0 and op.mem.disp >= 8: mx = max(mx, (op.mem.disp - 8) // 4 + 1)
            if mn == 'push': d -= 4
            elif mn == 'pop': d += 4
            elif mn == 'mov' and ins.op_str == 'ebp, esp': fp = True
            elif mn in ('sub', 'add') and ins.op_str.startswith('esp, ') and ins.operands[1].type == X.X86_OP_IMM: d += (-1 if mn == 'sub' else 1) * ins.operands[1].imm
            elif mn in ('pushal', 'pushad'): d -= 32
            elif mn in ('popal', 'popad'): d += 32
            elif mn == 'leave': d = 0
            if mn == 'ret':
                if ins.operands: retn = max(retn, ins.operands[0].imm // 4)
                break
            if mn == 'jmp':
                if ins.operands and ins.operands[0].type == X.X86_OP_IMM:
                    t = ins.operands[0].imm
                    if t >= a and t < a + 0x2000: pc = t; continue
                break
            if mn.startswith('j') and ins.operands and ins.operands[0].type == X.X86_OP_IMM:
                t = ins.operands[0].imm
                if a <= t < a + 0x2000: todo.append((t, d, fp))
            pc += ins.size
    return max(mx, retn), retn
for f, (n, conv) in sorted(decl.items()):
    a = int(f[4:], 16)
    if not (0x402000 <= a < 0x58f000): continue
    got, retn = args_of(a)
    if conv in ('__thiscall', '__fastcall'): continue
    if got > n: print(f, n, got, conv)
