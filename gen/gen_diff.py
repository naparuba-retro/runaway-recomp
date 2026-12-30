"""Differential testing of the recompiled functions against the ORIGINAL machine code, inside the running game (native mode).
For every 'pure' function (no Windows/COM/file calls, directly or through callees) the generated code gets a wrapper FUN_x that, for its first few calls,
  1. snapshots memory, runs the recompiled version (FUN_x_impl), snapshots again,
  2. restores memory, runs the original code (a stub holding the original first instructions + a jump into the original body), snapshots,
  3. reports the differences (return value and bytes written) and keeps the recompiled version's result.
The original text is mapped by native_boot.c; the stub prefixes (whole instructions, no relative branches) come from capstone here.
Usage: imported by gen_native.convert (diff_wrap(res, conv_info) -> res)."""
import re, os, bisect
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace(chr(92), '/')
GAME = __import__('os').environ.get('RUNAWAY_GAME', 'C:/Games/Runaway - A Road Adventure')
ALLOW = {'FUN_0040bf60', 'FUN_00590700', 'FUN_005903c0', 'FUN_0058fef0', 'FUN_00408e70', 'FUN_00409070', 'FUN_00402610', 'FUN_00402660', 'FUN_00402670', 'FUN_00402b50', 'FUN_004324b0', 'FUN_00402910', 'FUN_004048d0'}      # surface lock/unlock and blits: idempotent, treated as pure callees (never wrapped)
FORCE = {'FUN_0040dce0', 'FUN_0043cef0', 'FUN_0043d030', 'FUN_0043d1f0', 'FUN_0043d280', 'FUN_004332f0', 'FUN_004333c0', 'FUN_004334b0', 'FUN_00414110', 'FUN_004139b0', 'FUN_00412b10', 'FUN_00412840', 'FUN_00412ec0', 'FUN_00413720', 'FUN_00416e90', 'FUN_0042f800', 'FUN_00430cd0', 'FUN_0040cf90', 'FUN_0040e050', 'FUN_0042b8d0'}      # dialogue lines: they open the phrase file afresh each time, so running them twice is harmless
IMPURE = re.compile(r'unaff_|in_stack_|in_[A-Z]{2,3}|stack0x|\(code \*\*\)|native_unimplemented|FUN_005[89a][0-9a-f]{5}\(|FUN_005[89a][0-9a-f]{4}\((?<!FUN_00590700\()(?<!FUN_005903c0\()(?<!FUN_0058fef0\()|FUN_004073f0|FUN_00409af0|_Bink|\bSleep\(|\bprintf\(|\bnative_dbg|PeekMessage|GetMessage|FUN_0043b5f0|FUN_0043b6b0|FUN_00404e90|FUN_00405180|FUN_004054d0|FUN_00401d70|FUN_00401ed0|FUN_00436850|FUN_00436860|native_ftol|native_floor|native_ceil|in_ST|float10|\b[A-Z][a-z]+[A-Za-z]*A\(|\b(?:Create|Get|Set|Release|Lock|Unlock|Wait|Close|Open|Read|Write|Delete|Find|Show|Update|Load|Post|Send|Dispatch|Translate|Register|Destroy|Enable|Is)[A-Z][A-Za-z]*\(')
CALL = re.compile(r'(?<![A-Za-z0-9_])(FUN_[0-9a-f]{8})\(')
def parse_conv(decomp):
    conv = {}
    for m in re.finditer(r'(?m)^([A-Za-z_][A-Za-z_0-9 *]*?)\s+(__cdecl|__fastcall|__thiscall|__stdcall)?\s*\n?(FUN_[0-9a-f]{8})\(', decomp):
        ret = m.group(1).split()[-1] if m.group(1).split() else 'int'
        t = m.group(1).strip().split()[-1:] or ['int']; t = t[0]; conv[m.group(3)] = (m.group(2) or '__cdecl', 'void' if t == 'void' and '*' not in m.group(1) else ('byte' if t in ('byte', 'char', 'bool', 'undefined1', 'uchar') and '*' not in m.group(1) else ('word' if t in ('ushort', 'short', 'undefined2') and '*' not in m.group(1) else 'int')))
    return conv
def eligible(res):
    bodies = {}
    for m in re.finditer(r'(?ms)^int (?:__stdcall )?(FUN_[0-9a-f]{8})\(([^)]*)\)\n(.*?)(?=^int (?:__stdcall )?(?:thunk_)?FUN_[0-9a-f]{8}\(|\Z)', res):
        if not m.group(3).lstrip().startswith(('char', 'int ', 'byte', 'unsigned', 'undefined', 'ushort', 'uint', 'short', 'bool', 'float', 'double', 'code', 'HANDLE', 'HWND', 'DWORD', 'struct', 'LPSTR', 'void', 'long', 'ulong', 'ULONG', 'BOOL', 'WORD', 'HDC', 'HKEY', '_', '#', '{')): pass
        bodies.setdefault(m.group(1), (m.group(2), m.group(3)))
    impure = {f for f, (_, b) in bodies.items() if f not in ALLOW and f not in FORCE and (IMPURE.search(b) or b.count('{') < 1)}
    changed = True
    while changed:
        changed = False
        for f, (_, b) in bodies.items():
            if f in impure: continue
            for c in CALL.findall(b):
                if c != f and c not in ALLOW and c not in FORCE and (c in impure or c not in bodies): impure.add(f); changed = True; break
    return {f: v for f, v in bodies.items() if f not in impure}
def prefixes(addrs):
    import pefile, capstone
    pe = pefile.PE(GAME + '/' + os.environ.get('RUNAWAY_EXE', 'Runaway.exe')); base = pe.OPTIONAL_HEADER.ImageBase
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32); md.detail = True
    out = {}
    for a in addrs:
        try: code = pe.get_data(a - base, 32)
        except Exception: continue
        n = 0; ok = True
        for i in md.disasm(code, a):
            if i.mnemonic in ('jmp', 'call', 'ret') or i.mnemonic.startswith('j') or i.mnemonic in ('loop', 'loope', 'loopne', 'jecxz'): ok = False; break
            n += i.size
            if n >= 5: break
        if ok and 5 <= n <= 16: out[a] = code[:n]
    return out
EXTRA_MASKS = [0x00a27f24, 0x0067c0b8, 0x0067c0c0]      # a DirectDraw surface pointer that differs between two locks of the same surface


def timer_masks(res):
    t = open(ROOT + '/data/pid/decomp_labs.c', encoding='latin1').read(); m = re.search(r'(?ms)^// ==== FUN_0040ca90 @.*?(?=^// ==== )', t)
    if m: return sorted({int(x, 16) for x in re.findall(r'DAT_([0-9a-f]{8})', m.group(0))} | set(EXTRA_MASKS))
    m = re.search(r'(?ms)^int (?:__stdcall )?FUN_0040ca90\(.*?(?=^int (?:__stdcall )?FUN_[0-9a-f]{8}\()', res)
    return sorted({int(x, 16) for x in re.findall(r'DAT_([0-9a-f]{8})', m.group(0))}) if m else []
def diff_wrap(res, decomp_text):
    conv = parse_conv(decomp_text); el = eligible(res)
    pf = prefixes([int(f[4:], 16) for f in el if 0x402000 <= int(f[4:], 16) < 0x5a0000])
    names = [f for f in sorted(el) if f not in ALLOW and int(f[4:], 16) in pf and f in conv and conv[f][0] in ('__cdecl', '__fastcall', '__thiscall')]
    for f in names:
        params = el[f][0].strip(); n = 0 if not params else len(params.split(','))
        if n > 12 or f in ('FUN_0040ca90', 'FUN_004075c0'): continue
        res = re.sub(r'(?m)^int ' + f + r'\((?!\)\s*;)', 'int ' + f + '_impl(', res, count=1)
        # the prototype list at the top declared int FUN_x(); the wrapper takes the same name
        args = ','.join('a%d' % i for i in range(n)); decl = ' '.join('int a%d;' % i for i in range(n))
        cv = {'__cdecl': 0, '__thiscall': 1, '__fastcall': 2}[conv[f][0]]
        res += '''
int %s_impl();
int %s(%s) %s { int r1, r2; if (!native_diff_enter(0x%s, %d, %d, %d)) return %s_impl(%s);
  native_diff_snap(0); r1 = %s_impl(%s); native_diff_snap(1); native_diff_restore(0);
  { int av[12]; %s r2 = native_diff_orig(0x%s, av, %d, %d); }
  native_diff_snap(2); native_diff_report(0x%s, r1, r2, %d); native_diff_restore(1); native_diff_leave(); return r1; }
''' % (f, f, args, decl, f[4:], n, cv, {'void': 0, 'byte': 0xff, 'word': 0xffff, 'int': -1}[conv[f][1]], f, args, f, args, ' '.join('av[%d] = a%d;' % (i, i) for i in range(n)), f[4:], n, cv, f[4:], {'void': 0, 'byte': 255, 'word': 65535, 'int': -1}[conv[f][1]])
    tbl = ['/* generated by gen/gen_diff.py */', 'static const struct { unsigned a; unsigned char n; unsigned char b[16]; } native_pf[] = {']
    for f in names:
        a = int(f[4:], 16); b = pf[a]; tbl.append('{0x%08x,%d,{%s}},' % (a, len(b), ','.join(str(x) for x in b)))
    tbl.append('{0,0,{0}}};'); tbl.append('static const unsigned native_mask[] = {' + ''.join('0x%08x,' % a for a in timer_masks(res)) + '0};')
    open(ROOT + '/build/native_diff.inc', 'w').write(chr(10).join(tbl) + chr(10))
    return res, len(names)

def fragments(res):
    """Functions that are pieces of other functions (their bodies use registers/stack slots of a caller)."""
    out = set()
    rx = r'(?ms)^int (?:__stdcall )?(FUN_[0-9a-f]{8})\(([^)]*)\)\n(.*?)(?=^int (?:__stdcall )?(?:thunk_)?FUN_[0-9a-f]{8}\(|\Z)'
    for m in re.finditer(rx, res):
        if re.search(r'unaff_|in_stack_|stack0x|\bin_[A-Z]{2,3}\b', m.group(3)): out.add(m.group(1))
    return out


def jump_targets():
    """Addresses that are the target of a jmp / jcc (not a call) from the original code: a trampoline there would redirect the middle of an original
    function that is run as original machine code (Ghidra sometimes makes a function of a label inside another one)."""
    import pefile, capstone
    pe = pefile.PE(GAME + '/' + os.environ.get('RUNAWAY_EXE', 'Runaway.exe')); base = pe.OPTIONAL_HEADER.ImageBase
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32); md.detail = True
    lo, hi = 0x402000, 0x5a0000; code = pe.get_data(lo - base, hi - lo); out = set(); off = 0
    while off < len(code):
        end = off
        for i in md.disasm(code[off:], lo + off):
            end = i.address + i.size - lo
            if (i.mnemonic == 'jmp' or i.mnemonic.startswith('j')) and i.operands and i.operands[0].type == capstone.x86.X86_OP_IMM: out.add(i.operands[0].imm)
        off = end + 1 if end > off else off + 1
    return out


def adapters(defs, decomp, skip=()):
    """ORIGINAL code calls its __fastcall / __thiscall / __stdcall functions with arguments in ecx/edx and expects the callee to pop the stack ones, while
    our C functions are cdecl.  Writes build/native_adapt.inc: (address, register arguments, stack arguments) for the trampolines that need a converting thunk."""
    import pefile, capstone
    pe = pefile.PE(GAME + '/' + os.environ.get('RUNAWAY_EXE', 'Runaway.exe')); base = pe.OPTIONAL_HEADER.ImageBase
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    conv = parse_conv(decomp); rows = []; odd = []
    def ret_pop(a):      # follow the control flow from the entry (not into calls) to the first ret: its operand
        todo = [a]; seen = set()
        while todo:
            x = todo.pop()
            while x not in seen and 0x402000 <= x < 0x5a0000:
                seen.add(x); ins = next(md.disasm(pe.get_data(x - base, 16), x), None)
                if ins is None: break
                if ins.mnemonic == 'ret': return int(ins.op_str, 0) if ins.op_str else 0
                imm = int(ins.op_str, 16) if ins.op_str.startswith('0x') else None
                if ins.mnemonic == 'jmp':
                    if imm is None: break
                    x = imm; continue
                if ins.mnemonic.startswith('j') and imm is not None: todo.append(imm)
                x += ins.size
        return None
    for f in defs:
        if f in skip or f in SCALE_CB or f not in conv or conv[f][0] == '__cdecl': continue
        a = int(f[4:], 16); pop = ret_pop(a)
        nreg = {'__fastcall': 2, '__thiscall': 1, '__stdcall': 0}[conv[f][0]]
        h = re.search(f + r'\(([^)]*)\)\s*\{', decomp); n = len(h.group(1).split(',')) if h and h.group(1).strip() not in ('', 'void') else 0
        if pop is None: odd.append((f, conv[f][0], n)); continue      # no ret reachable (shared tail)
        stack = pop // 4 if pop else max(n - nreg, 0)      # no pop but more parameters than registers: the caller cleans, and the decompiler's register parameters are often phantoms
        rows.append('{0x%08x,%d,%d,%d},' % (a, nreg, stack, pop))
    open(ROOT + '/build/native_adapt.inc', 'w').write('/* generated by gen/gen_diff.py */' + chr(10) + 'static const struct { unsigned a; unsigned char reg, stack; unsigned short pop; } native_adapt[] = {' + chr(10) + chr(10).join(rows) + chr(10) + '{0,0,0,0}};' + chr(10))
    return len(rows), odd


NOPFX = []      # kept-original functions without a prefix stub: their original code stays intact (no trampoline)
def keep_original(res, names, decomp_text, extra=()):
    """Functions whose x87 code the decompiler cannot express (implicit ST0 values): the generated body is renamed FUN_x_recompiled and FUN_x becomes a wrapper that
    runs the ORIGINAL machine code (through a stub holding its first instructions).  Written to build/native_orig.inc (prefix table)."""
    conv = parse_conv(decomp_text); out = []; done = []
    pf = prefixes([int(f[4:], 16) for f in names])
    for f in sorted(names):
        a = int(f[4:], 16)
        generic = os.environ.get('RUNAWAY_GAMEID', 'runaway1') != 'runaway1'      # other games: a function that is not trampolined is intact, call it directly
        if generic and not re.search(r'(?m)^[A-Za-z_][^\n;#]*\b' + f + r'\([^;\n]*$|^[A-Za-z_][^\n;#]*\b' + f + r'\([^;\n]*\)\s*\{', res) and not re.search(r'(?m)^[A-Za-z_][^\n]*\b' + f + r'\([^\n;]*\)[^;\n]*$', res):      # no C body at all (the decompiler failed or returned a long double): jump straight to the original code
            res += '\n__declspec(naked) int %s() { __asm { mov eax, 0x%08x } __asm { jmp eax } }\n' % (f, a); continue
        if (a not in pf and not generic) or f not in conv or conv[f][0] not in ('__cdecl', '__fastcall', '__thiscall'): print('keep_original: cannot', f, conv.get(f)); continue
        m = re.search(r'(?m)^int ' + f + r'\(([^)]*)\)', res)
        if not m: continue
        n = 0 if not m.group(1).strip() else len(m.group(1).split(','))
        n = NARGS.get(f, n)
        cv = {'__cdecl': 0, '__thiscall': 1, '__fastcall': 2}[conv[f][0]]
        if re.search(r'(?m)^int ' + f + r'\(\) \{ return native_unimplemented\(', res):      # it did not compile: only the decompiler's signature knows the parameters
            h = re.search(r'(?:' + f + r')\(([^)]*)\)\s*\{', decomp_text)
            if h and h.group(1).strip() not in ('', 'void'): n = len(h.group(1).split(','))
        if f in SCALE_CB: n, cv = 2, 0
        if generic and a >= int(os.environ.get('RUNAWAY_CRT_START', '0x5b4000'), 16): cv = 0      # the CRT is all cdecl: ECX read in a prologue made the decompiler say thiscall/fastcall
        res = re.sub(r'(?m)^int ' + f + r'\((?!\)\s*;)', 'int ' + f + '_recompiled(', res, count=1)
        args = ','.join('a%d' % i for i in range(n)); decl = ' '.join('int a%d;' % i for i in range(n))
        if generic and cv == 0 and (a not in pf or a >= int(os.environ.get("RUNAWAY_CRT_START", "0x5b4000"), 16)):      # intact original (no trampoline), cdecl: jump straight to it, whatever arguments (varargs too) the caller pushed
            res += '\n__declspec(naked) int %s() { __asm jmp ds:[0x%s] }\n' % (f, '%08x' % a) if False else '\n__declspec(naked) int %s() { __asm { mov eax, 0x%08x } __asm { jmp eax } }\n' % (f, a)
        else:
            res += '\nint %s(%s) %s { int av[12]; %s return native_orig_call(0x%s, av, %d, %d); }\n' % (f, args, decl, ' '.join('av[%d] = a%d;' % (i, i) for i in range(n)), f[4:], n, cv)
        if a in pf: done.append((a, pf[a]))
        else: NOPFX.append(f)
    done = done + list(extra)
    tbl = ['/* generated by gen/gen_diff.py: original-code stubs */', 'static const struct { unsigned a; unsigned char n; unsigned char b[16]; } native_of[] = {']
    for a, b in done: tbl.append('{0x%08x,%d,{%s}},' % (a, len(b), ','.join(str(x) for x in b)))
    tbl.append('{0,0,{0}}};'); open(ROOT + '/build/native_orig.inc', 'w').write(chr(10).join(tbl) + chr(10))
    return res, len(done)


# scene scale callbacks (x, y) the decompiler took for __fastcall: they read both from the stack, nothing from ecx/edx
SCALE_CB = {'FUN_004652b0', 'FUN_004a3bf0', 'FUN_004b2890', 'FUN_00516f90', 'FUN_0053fb30', 'FUN_0056e080', 'FUN_005812e0'}

# parameter counts the decompiler lost (checked in the original code)
NARGS = {'FUN_0040a200': 8}      # the 3D sound effect: kind, position (3), listener (3), volume; the decompiler saw 4 (tools/fixargs.py restores them at the call sites)
NARGS.update({f: 2 for f in ('FUN_004522f0', 'FUN_0045e590', 'FUN_0046d820', 'FUN_00472b80', 'FUN_00478a50', 'FUN_00481770', 'FUN_00492be0', 'FUN_0049a8d0', 'FUN_004e12e0', 'FUN_004f0ee0', 'FUN_00567030', 'FUN_0057b8d0')})      # the scene (x, y) -> screen position callbacks (tools/experiments/audit_args_asm.py)


def keep_original_stubs(res, names, decomp):
    """Stubbed functions (they did not compile): run the ORIGINAL machine code instead, with the parameter count of the decompiler's signature.
    Adds their prefixes to build/native_orig.inc (appended: call before keep_original writes the file, see gen_native)."""
    conv = parse_conv(decomp); pf = prefixes([int(f[4:], 16) for f in names]); done = []; skipped = []
    for f in sorted(names):
        a = int(f[4:], 16)
        m = re.search(r'(?m)^int ' + f + r'\(\) \{ return native_unimplemented\(0x[0-9a-f]{8}, "' + f + r'"\); \}$', res)
        if not m: continue
        generic = os.environ.get('RUNAWAY_GAMEID', 'runaway1') != 'runaway1'      # other games: a function that is not trampolined is intact, call it directly
        if (a not in pf and not generic) or f not in conv or conv[f][0] not in ('__cdecl', '__fastcall', '__thiscall'): skipped.append(f); continue
        h = re.search(r'(?:' + f + r')\(([^)]*)\)\s*\n?\s*\{', decomp)
        n = 0 if not h or not h.group(1).strip() or h.group(1).strip() == 'void' else len(h.group(1).split(','))
        n = NARGS.get(f, n)
        if n > 12: skipped.append(f); continue
        args = ','.join('a%d' % i for i in range(n)); decl = ' '.join('int a%d;' % i for i in range(n))
        new = 'int %s(%s) %s { int av[12]; %s return native_orig_call(0x%s, av, %d, %d); }' % (f, args, decl, ' '.join('av[%d] = a%d;' % (i, i) for i in range(n)), f[4:], n, {'__cdecl': 0, '__thiscall': 1, '__fastcall': 2}[conv[f][0]])
        res = res.replace(m.group(0), new)
        if a in pf: done.append((a, pf[a]))
    return res, done, skipped
