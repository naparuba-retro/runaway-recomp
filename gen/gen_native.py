"""Native recompilation, step 1: every function of the decompilation as C that compiles with the project's compiler.
Takes the output of gen_handlers.py run on ALL functions (see tools/experiments/full_recompile.py: gen_all) and converts it:
 - prototype-style definitions become K&R definitions (calls with any number of arguments compile, like the original's compiler allowed),
 - prototypes become `int FUN_x();`.
Usage: python -I gen/gen_native.py     ->  build/native_all.inc"""
import os, re, shutil, subprocess, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace(chr(92), '/')
BUILD = ROOT + '/build'; GEN = ROOT + '/gen'
KEEP = ['handlers_gen.inc', 'savevars_gen.inc']
GAMEID = os.environ.get('RUNAWAY_GAMEID', 'runaway1')
SOUND_PORTED = set(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'sound_ported.txt')).read().split()) if os.path.exists(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'sound_ported.txt')) else set()

def gen_all():
    kept = [k for k in KEEP if os.path.exists(BUILD + '/' + k)]
    for k in kept: shutil.copy2(BUILD + '/' + k, BUILD + '/' + k + '.keep')
    try:
        if os.environ.get('RUNAWAY_EXE', 'Runaway.exe') != 'Runaway.exe':      # another game: no scene/handler tables, every function is converted the same way
            src = open(GEN + '/gen_handlers_generic.py', encoding='utf-8').read().replace("DATA = ROOT + '/data'", "DATA = ROOT + '/data/pid'")
            src = src.replace(", 'com_call(', t)", ", lambda m: m.group(0), t)")      # the COM calls are real calls through the vtables
            tmp = GEN + '/_gen_all_tmp.py'; open(tmp, 'w', encoding='utf-8').write(src)
            r = subprocess.run([sys.executable, '-I', tmp], capture_output=True, text=True, cwd=BUILD); print(r.stdout.strip().splitlines()[-1:], r.stderr[-400:])
            os.remove(tmp); return open(BUILD + '/handlers_gen.inc', encoding='latin1').read()
        src = open(GEN + '/gen_handlers.py', encoding='utf-8').read()
        a = 'funcs = [f for f in funcs if f not in excl]'; assert a in src
        inject = a + chr(10) + "for _f in FULLBODY: body[_f] = FULLBODY[_f]" + chr(10) +             "funcs = sorted(f for f in FULLBODY if re.search(r'(?m)^(?:[A-Za-z_][A-Za-z_0-9 *]*\s+)?' + f + chr(92) + '(', body[f]))" + chr(10)
        src = src.replace(", 'com_call(', t)", ", lambda m: m.group(0), t)")      # native: the COM calls are real calls through the vtables
        src = src.replace("DATA = ROOT + '/data'", "DATA = ROOT + '/data/pid'")      # decompilation with committed parameter signatures (ghidra/ExportDecompPid.java)
        tmp = GEN + '/_gen_all_tmp.py'; open(tmp, 'w', encoding='utf-8').write(src.replace(a, inject, 1))
        r = subprocess.run([sys.executable, '-I', tmp], capture_output=True, text=True, cwd=BUILD); print(r.stdout.strip().splitlines()[-1:], r.stderr[-300:])
        os.remove(tmp); return open(BUILD + '/handlers_gen.inc', encoding='latin1').read()
    finally:
        for k in kept: shutil.move(BUILD + '/' + k + '.keep', BUILD + '/' + k)
def split_params(s):
    out = []; d = 0; cur = ''
    for ch in s:
        if ch in '([': d += 1
        if ch in ')]': d -= 1
        if ch == ',' and d == 0: out.append(cur.strip()); cur = ''
        else: cur += ch
    if cur.strip(): out.append(cur.strip())
    return out
def pname(p):
    m = re.search(r'([A-Za-z_][A-Za-z_0-9]*)\s*(?:\[[^\]]*\])?\s*$', p)
    return m.group(1) if m else None
def failing():      # native/failing.txt: the functions that do not compile as decompiled (accumulated by tools/experiments/full_recompile.py runs)
    p = ROOT + ('/native/failing.txt' if GAMEID == 'runaway1' else '/seed/' + GAMEID + '/failing.txt')
    return set(open(p).read().split()) if os.path.exists(p) else set()
def type_size(t, arr):
    t = t.strip(); n = 1
    for a in re.findall(r'\[(\d+)\]', arr or ''): n *= int(a)
    if '*' in t: return 4 * n
    base = re.sub(r'(unsigned|signed|const|struct)', '', t).strip()
    sz = {'char': 1, 'byte': 1, 'undefined1': 1, 'bool': 1, 'uchar': 1, 'undefined': 1, 'short': 2, 'ushort': 2, 'undefined2': 2, 'int': 4, 'uint': 4, 'undefined4': 4, 'float': 4, 'long': 4, 'ulong': 4, 'dword': 4, 'DWORD': 4, 'HANDLE': 4, 'LPVOID': 4, 'code': 4, 'double': 8, 'undefined8': 8, 'longlong': 8, 'ulonglong': 8, 'undefined3': 3, 'int3': 3, 'uint3': 3, 'float10': 10}.get(base)
    return sz * n if sz else None
def stack_frames(text):
    """Ghidra's stack locals (local_xx, uStack_xx, ...) sit at consecutive addresses and the code often indexes past one into the next (a table split in
    several arrays...): the compiler is free to place separate locals anywhere, so every function's stack locals become one packed struct, in memory order
    (the larger the distance from the frame, the lower the address)."""
    L = text.split(chr(10)); out = []; i = 0; n = 0
    rx = re.compile(r'^\s+(.+?[ *])((?:local|[a-z]*Stack)_[0-9a-f]+)\s*((?:\[[^\]]*\])*);\s*$')
    while i < len(L):
        l = L[i]; out.append(l); i += 1
        if re.match(r'^int FUN_[0-9a-f]{8}\(.*\)\s*$', l) and not l.rstrip().endswith(';'):
            j = i
            while j < len(L) and L[j].strip() != '{': j += 1
            if j >= len(L) or j - i > 6: continue
            k = j + 1; decl = []
            while k < len(L) and L[k].strip() != '': decl.append(k); k += 1
            stk = [(int(rx.match(L[d]).group(2).split('_')[-1], 16), d, rx.match(L[d])) for d in decl if rx.match(L[d])]
            if len(stk) < 2: continue
            name = re.match(r'int (FUN_[0-9a-f]{8})', l).group(1)
            stk.sort(key=lambda t: (-t[0], t[1])); drop = {t[1] for t in stk}
            out.extend(L[i:j + 1])      # the parameter declarations and the brace
            members = []; prev_end = None      # padding for the slots Ghidra did not name, so that the distances between locals stay the same
            for dist, _, m in stk:
                if prev_end is not None and prev_end > 0 and prev_end > dist and prev_end - dist < 4096: members.append('char pad_%d[%d];' % (dist, prev_end - dist))
                members.append(('unsigned char %s_b[3];' % m.group(2)) if re.fullmatch(r'\s*(?:undefined3|int3|uint3)\s*', m.group(1)) and not m.group(3) else '%s%s%s;' % (m.group(1), m.group(2), m.group(3)))
                sz = type_size(m.group(1), m.group(3)); prev_end = (dist - sz) if sz else None
            if prev_end is not None and 0 < prev_end <= 256: members.append('char pad_tail[%d];' % prev_end)      # the unnamed slots between the last local and the return address (a structure may spill over them)
            body = ['  struct { ' + ' '.join(members) + ' } Lstk;']
            body = ['#pragma pack(push,1)'] + body + ['#pragma pack(pop)']
            for _, _, m in stk: body.append(('#define %s (*(unsigned*)Lstk.%s_b)' % (m.group(2), m.group(2))) if re.fullmatch(r'\s*(?:undefined3|int3|uint3)\s*', m.group(1)) and not m.group(3) else '#define %s Lstk.%s' % (m.group(2), m.group(2)))
            out[-1 - (j - i):-1 - (j - i)] = []      # (kept in order; the defines go right after the brace)
            out.extend(body)
            for d in decl:
                if d not in drop: out.append(L[d])
            # the rest of the function, then the undefs after its closing brace
            r = k; depth = 1
            while r < len(L):
                depth += L[r].count('{') - L[r].count('}')
                out.append(L[r]); r += 1
                if depth <= 0: break
            out.extend('#undef %s' % m.group(2) for _, _, m in stk)
            i = r; n += 1
    return chr(10).join(out)
FIXUPS = [      # (regex, replacement) applied to the whole text: families of decompiler artifacts found while making functions compile
    (r'(?<![A-Za-z0-9_])p\(\*\((unsigned (?:char|short|int))\*\)\(\(char\*\)&(uStack_[0-9a-f]+)\+(\d+)\)\)', r'(*(\1*)((char*)&p\2+\3))'),      # the generator's field patch ate the first letter of puStack_xx
    (r'\(\*(DAT_[0-9a-f]{8}) \+ (0x[0-9a-f]+)\)', r'(*(int*)\1 + \2)'),      # *COM_pointer + method offset
    (r'\(\(\*\(unsigned\*\)\(\(char\*\)&puStack_b8 \+ 1\)\) & 0xffffff\) = 0xfa;', r'*(unsigned short*)((char*)&puStack_b8 + 1) = 0xfa; *((char*)&puStack_b8 + 3) = 0;'),
    (r'(?<![A-Za-z0-9_(])\*(DAT_008fe9d0)\b', r'*(int*)\1'),
    (r'(?<![A-Za-z0-9_(])\*(DAT_0074f494)\b', r'*(int*)\1'),
]
FUNCFIX = {
    'FUN_0042daf0': [('  iVar5 = 0;' + chr(10) + '  iVar3 = 0;' + chr(10) + '  iVar6 = 600;', '  native_dbg("menu bg src DAT_005e1e1c", (unsigned)DAT_005e1e1c); native_dbg("DAT_00a85968", (unsigned)DAT_00a85968); native_dbg("DAT_00a34c80", (unsigned)DAT_00a34c80);' + chr(10) + '  iVar5 = 0;' + chr(10) + '  iVar3 = 0;' + chr(10) + '  iVar6 = 600;'), ('uVar2 = FUN_0042ab60();', 'touch_menu(); uVar2 = FUN_0042ab60();')],      # the options screen is on
    'FUN_0040ee10': [      # _local_8 (4 bytes) over a char[3] array
        ('local_8 = (*(unsigned*)((char*)&s_RESOURCE_S00_005c35c4 + 8));', '*(unsigned*)local_8 = (*(unsigned*)((char*)&s_RESOURCE_S00_005c35c4 + 8));'),
        ("local_8 = CONCAT13(param_1 + '0',local_8);", "*(unsigned*)local_8 = CONCAT13(param_1 + '0',*(unsigned*)local_8);"),
    ],
    'FUN_00414110': [('  cVar4 = DAT_005ffbeb;', '  native_dbg("speak mode", (unsigned)param_1); native_dbg("  a2", param_2); native_dbg("  a3", param_3); cVar4 = DAT_005ffbeb;')],
    'FUN_00412ec0': [      # the x87 expressions the decompiler dropped (fild, fmul [0x5a6658] = 0.9, __ftol)
        ('uVar18 = native_ftol();' + chr(10) + '    local_2b4 = (undefined4)uVar18;' + chr(10) + '  }', 'uVar18 = (int)((double)(unsigned)(unsigned short)uVar2 * *(double*)0x5a6658);' + chr(10) + '    local_2b4 = (undefined4)uVar18;' + chr(10) + '  }'),
        ('uVar18 = native_ftol();' + chr(10) + '      local_2b4 = (undefined4)uVar18;' + chr(10) + '      bVar11', 'uVar18 = (int)((double)(unsigned)(local_2b4 & 0xffff) * *(double*)0x5a6658);' + chr(10) + '      local_2b4 = (undefined4)uVar18;' + chr(10) + '      bVar11'),
    ],
    'FUN_0052d880': [      # the epilogue's line 15 blinks a head (its only use) on a resource that holds none: wild writes, harmless by luck in the original, a crash here
        ('FUN_00439b40(uVar2);', ';      /* no head to blink here */'),
    ],
    'FUN_004365d0': [      # credits: these two offsets are scaled twice (here, then by the pointer cast of apply_gptr), far outside the 16 MB buffer (machine code: +0x12c000, +0x4ec000 bytes)
        ('DAT_00a34c90 = DAT_00951588 + 0x4b000 * 4;', 'DAT_00a34c90 = *(int*)0x951588 + 0x12c000;'),
        ('DAT_005d4fb4 = DAT_00951588 + 0x13b000 * 4;', 'DAT_005d4fb4 = *(int*)0x951588 + 0x4ec000;'),
    ],
    'FUN_0043a6a0': [('iVar1 = _BinkOpen_8(param_2,0);', 'iVar1 = _BinkOpen_8(param_2,0); native_dbgs("BinkOpen", (char*)param_2); native_dbg("BinkOpen result", iVar1); native_dbgs("Bink error", native_binkerr());')],
    'FUN_004075c0': [('switchD_004075fd_caseD_1c:' + chr(10) + '  if (param_3 == 0) {', 'switchD_004075fd_caseD_1c:' + chr(10) + '  if (param_3 == 0 && native_no_pause && native_win_ready()) return 0;      /* scripted tests: keep running without the focus */' + chr(10) + '  if (param_3 == 0) {'), ('  if (param_2 < 0x201) {', '  native_dbg("wndproc msg", param_2);' + chr(10) + '  if (param_2 < 0x201) {'), ('  LVar1 = DefWindowProcA(param_1,param_2,param_3,param_4);', '  native_dbg("defproc", param_2); LVar1 = DefWindowProcA(param_1,param_2,param_3,param_4); native_dbg("defproc done", LVar1);'), ('if (param_2 < 0x201) {', 'param_4 = touch_map(param_2, param_4); if (touch_filter(param_1, param_2, param_3, param_4)) return 0;' + chr(10) + '  if (param_2 < 0x201) {')],
    'FUN_004224e0': [("DAT_0092eae4 = '\\0';\n  do {\n    FUN_004073f0();", "DAT_0092eae4 = '\\0';\n  touch_confirm_start();\n  do {\n    FUN_004073f0();\n    touch_confirm(param_1);")],      # yes/no by touch
    'FUN_00411850': [("if (DAT_00a85979 != '\\x02') {", "touch_bag();" + chr(10) + "  if (DAT_00a85979 != '\\x02') {")],      # the bag is on screen (native_touch.c)
    'FUN_004073f0': [('BVar1 = PeekMessageA(', 'touch_tick();' + chr(10) + '  BVar1 = PeekMessageA(')],
    'FUN_00420f90': [('FUN_0041f150();', 'touch_saves(); FUN_0041f150();')],      # the list of saved games is on screen
    'FUN_00421ae0': [('FUN_0041f150();', 'touch_saves(); FUN_0041f150();')],      # the list of saved games is on screen
    'FUN_00422620': [('FUN_0041f150();', 'touch_saves(); FUN_0041f150();')],      # the list of saved games is on screen
    'FUN_0047ae30': [('int FUN_0047ae30()' + chr(10) + chr(10) + '{', 'int FUN_0047ae30()' + chr(10) + chr(10) + '{' + chr(10) + '  touch_puzzle();')],      # a puzzle screen is on (digicode, safe, music keys)
    'FUN_00519180': [('int FUN_00519180()' + chr(10) + chr(10) + '{', 'int FUN_00519180()' + chr(10) + chr(10) + '{' + chr(10) + '  touch_puzzle(); touch_safe();')],      # a puzzle screen is on (digicode, safe, music keys)
    'FUN_00501590': [('pcVar1 = "";', 'pcVar1 = (char*)0x5ae950;')],      # Joshua's machine: the notes are counted against the answer (the decompiler showed its address as an empty string)
    'FUN_00501490': [('int FUN_00501490()' + chr(10) + chr(10) + '{', 'int FUN_00501490()' + chr(10) + chr(10) + '{' + chr(10) + '  touch_puzzle();')],      # a puzzle screen is on (digicode, safe, music keys)
    'FUN_00433ba0': [("if (DAT_00a85979 != '\\x02') {", "touch_scene();" + chr(10) + "  if (DAT_00a85979 != '\\x02') {")],
    'FUN_004016a0': [('if (iVar1 == 0) {', 'native_dbg("iVar1", iVar1); if (iVar1 == 0) {'), (' (**(code **)(*(int*)DAT_007a3d44 + 8))(DAT_007a3d44);', ' native_dbg("release", (unsigned)DAT_007a3d44); (**(code **)(*(int*)DAT_007a3d44 + 8))(DAT_007a3d44);'), ('iVar1 = (**(code **)(*(int*)DAT_0074fd00 + 0x54))(DAT_0074fd00,0x400,0x300,0x10,0,0);', 'native_dbg("dd", (unsigned)DAT_0074fd00); native_dbg("vt", *(unsigned*)DAT_0074fd00); native_dbg("slot", *(unsigned*)(*(unsigned*)DAT_0074fd00 + 0x54)); ' + 'iVar1 = (**(code **)(*(int*)DAT_0074fd00 + 0x54))(DAT_0074fd00,0x400,0x300,0x10,0,0);')],      # per function: plain (old, new) replacements, for the places where the decompiler lost a register or a stack slot (see docs/NATIVE.md)
    'FUN_00401850': [      # DirectDraw start; the varargs sscanf lost its 11 pointers
        ('uStack_8', 'param_2'),
        ('  FUN_004016a0();', '  native_dbg("dd2 hr", iVar4); native_dbg("hwnd", DAT_007fe610); FUN_004016a0();'),
        ('(DAT_0074fd00,param_2,0x11)', '(DAT_0074fd00,DAT_007fe610,0x11)'),      # SetCooperativeLevel got an uninitialised "window": Wine then cannot show anything
        ('  if (iVar4 != 0) goto FUN_00401ccd;', '  native_dbg("hr-final", iVar4); if (iVar4 != 0) goto FUN_00401ccd;'),
        ('(**(code **)*unaff_EDI)(unaff_EDI,', '(**(code **)*(int*)local_144[0])(local_144[0],'),
        ('local_144[0] = 0;' + chr(10), 'native_caps[0] = 4; native_caps[1] = native_caps[2] = native_caps[3] = 0;' + chr(10)),
        ('&stack0xfffffeb0', 'native_caps'),
        ('FUN_00590560(local_100,s___x__x__x__x__x__x__x__x__x__x___005c31d0);', '{ unsigned t2, t3; FUN_00590560(local_100,s___x__x__x__x__x__x__x__x__x__x___005c31d0,local_130,&t2,&t3,local_120,local_120+4,local_120+8,local_120+12,local_120+16,local_120+20,local_120+24,local_120+28); *(unsigned short*)(local_130+4) = (unsigned short)t2; *(unsigned short*)(local_130+6) = (unsigned short)t3; }'),
    ],
}
if GAMEID != 'runaway1': FUNCFIX = {}      # the hand fixes are Runaway 1's
GLOBALFIX = [
    ('(**(code **)(*(int*)((int *)DAT_0074fd00) + 0x54))(((int *)DAT_0074fd00),0x400,0x300,0x18,0,0);', '1; /* 24-bit mode refused: Windows gives a 32-bit desktop surface, and the 24-bit drawing code then reads it wrongly */'),
    ('((void(*)())', '((int(*)())'),
    ('pcStack_34 = FUN_0040a500;', 'pcStack_34 = (code*)FUN_0040a500;'),
    ('FUN_0043ac00(DAT_009515a0,FUN_0043fa90,1,DAT_008be210);', 'FUN_0043ac00(DAT_009515a0,FUN_0043fa90,1,DAT_008be210,0,0x8ca,0);'),      # call sites whose arguments the decompiler dropped (verified against the machine code)
    ('iVar2 = FUN_00401850();', 'iVar2 = FUN_00401850(3, DAT_007fe610);'),
]
def apply_funcfix(text):
    for name, reps in FUNCFIX.items():
        a = text.find(chr(10) + 'int %s(' % name)
        while a >= 0 and text.startswith(';', text.find(chr(10), a + 1) - 1): a = text.find(chr(10) + 'int %s(' % name, a + 1)      # skip a prototype
        if a < 0: continue
        b = text.find(chr(10) + 'int FUN_', a + 5)
        blk = text[a:b if b >= 0 else len(text)]
        for old, new in reps:
            if old not in blk: print('FUNCFIX: not found in %s: %r' % (name, old[:40]))
            blk = blk.replace(old, new)
        text = text[:a] + blk + (text[b:] if b >= 0 else '')
    return text
def apply_gptr(text):
    """Globals that Ghidra's decompiler typed as a pointer inside a given function (data/global_ptrs.txt, from ghidra/ExportGlobalPtrs.java): the
    generated globals.h declares them as int, so pointer arithmetic (scaled by the pointee size) and indexing must see the pointer type there."""
    fp = ROOT + '/data/global_ptrs.txt'
    if not os.path.exists(fp): return text
    gp = {}
    for l in open(fp).read().splitlines():
        p = l.split(' ', 3)
        if len(p) == 4 and p[0] == 'G' and re.match(r'DAT_[0-9a-f]{8}$', p[2]) and re.match(r'[A-Za-z_0-9 ]+ [*]+$', p[3]): gp.setdefault('FUN_' + p[1].lstrip('0').zfill(8), {})[p[2]] = p[3]
    out = []; pos = 0; n = 0
    heads = [m for m in re.finditer(r'(?m)^int (?:__stdcall )?(FUN_[0-9a-f]{8})\((?![^\n]*\)\s*;\s*$)', text)]
    for i, m in enumerate(heads):
        a = m.start(); b = heads[i + 1].start() if i + 1 < len(heads) else len(text)
        blk = text[a:b]; d = gp.get(m.group(1))
        if d:
            for dat, t in d.items():
                blk2 = re.sub(r'(?<![&A-Za-z0-9_])' + dat + r'(?![A-Za-z0-9_])(?!\s*=[^=])(?!\s*[.])', '((' + t + ')' + dat + ')', blk)
                if blk2 != blk: n += 1; blk = blk2
        out.append(text[pos:a]); out.append(blk); pos = b
    out.append(text[pos:]); print('pointer-typed globals applied:', n)
    return ''.join(out)
HITS = ['FUN_0040b680', 'FUN_0040b2b0', 'FUN_0040ae70', 'FUN_00417290', 'FUN_00414f70', 'FUN_00404b50', 'FUN_00404d10', 'FUN_004139b0', 'FUN_00414110']      # (debugging)
STDCALL = ['FUN_004075c0', 'FUN_0040ca90'] if GAMEID == 'runaway1' else open(ROOT + '/seed/' + GAMEID + '/stdcall.txt').read().split()      # window procedure, multimedia timer callback (other games: seed/<game>/stdcall.txt)
def float_com(text):
    """The same for COM calls: a `(float)x` argument on a line that calls through a vtable."""
    out = []
    for line in text.split(chr(10)):
        if '(code **)' in line and '(float)' in line:
            res = ''; i = 0
            while True:
                j = line.find('(float)', i)
                if j < 0: res += line[i:]; break
                k = j + 7; res += line[i:j]
                if k < len(line) and line[k] == '(':
                    d = 0; e = k
                    while e < len(line):
                        d += line[e] == '('; d -= line[e] == ')'; e += 1
                        if d == 0: break
                else:
                    e = k
                    while e < len(line) and (line[e].isalnum() or line[e] in '_.'): e += 1
                res += 'native_f(' + line[j:e] + ')'; i = e
            line = res
        out.append(line)
    return chr(10).join(out)
def float_args(text):
    """K&R calls promote a float argument to a double (8 bytes); the original pushed 4: pass the float's bits as an int."""
    out = []; i = 0; rx = re.compile(r'FUN_[0-9a-f]{8}\(')
    while True:
        m = rx.search(text, i)
        if not m: out.append(text[i:]); break
        j = m.end(); depth = 1; k = j; args = []; cur = j
        while k < len(text) and depth > 0:
            c = text[k]
            if c in '([': depth += 1
            elif c in ')]': depth -= 1
            if (c == ',' and depth == 1) or depth == 0: args.append(text[cur:k]); cur = k + 1
            k += 1
        new = [('native_f(%s)' % a.strip()) if a.strip().startswith('(float)') else a for a in args]
        if new != args:
            out.append(text[i:j] + ','.join(new) + ')'); i = k
        else:
            out.append(text[i:j]); i = j
    return ''.join(out)
def convert(text):
    text = re.sub(r'(?ms)^// ==== (?!FUN_|thunk_)\S+ @ [0-9a-f]+\n.*?(?=^// ==== |' + ('' if GAMEID == 'runaway1' else '^int (?:__\w+ )?FUN_|^#|') + r'\Z)', '', text)      # the CRT's own named library functions: the compiler's runtime provides them
    text = re.sub(r'(?m)^int thunk_FUN_[0-9a-f]{8}\(\)\{return 0;\}\s*$', '', text)      # the port generator's no-op thunks: the real ones are defined
    text = re.sub(r'(?m)^(?:static )?[A-Za-z_][A-Za-z_0-9]*(?: ?\*)*(?: __\w+)? (thunk_FUN_[0-9a-f]{8})\(', lambda m: 'int ' + m.group(1) + '(', text)
    for rx, rep in FIXUPS: text = re.sub(rx, rep, text)
    # COM method calls: the interface pointer is a global of whatever type the decompiler guessed; read it as an int either way
    text = re.sub(r'\(\*\*\(code \*\*\)\(\*(DAT_[0-9a-f]{8}) \+ (0x[0-9a-f]+|\d+)\)\)\(', r'(**(code **)(*(int*)\1 + \2))(', text)
    text = re.sub(r'\(\*\*\(code \*\*\)\*(DAT_[0-9a-f]{8})\)\(', r'(**(code **)*(int*)\1)(', text)
    text = re.sub(r'(_DAT_[0-9a-f]{8}) = (\w+\._\d+_([12])_);', lambda m: '*(%s*)&%s = %s;' % ('unsigned short' if m.group(3) == '2' else 'unsigned char', m.group(1), m.group(2)), text)      # a _DAT_ global is 4 bytes wide, the store is 1 or 2
    def field(m):      # Ghidra's NAME._k_n_ : n bytes at byte k of NAME (lvalue or rvalue)
        k, n = int(m.group(2)), int(m.group(3)); t = {1: 'unsigned char', 2: 'unsigned short', 4: 'unsigned'}.get(n)
        if t: return '(*(%s*)((char*)&%s + %d))' % (t, m.group(1), k)
        return '((*(unsigned*)((char*)&%s + %d)) & 0xffffff)' % (m.group(1), k)
    text = re.sub(r'(\w+)\._(\d+)_(\d)_', field, text)      # Ghidra's byte-field accesses to a variable
    text = re.sub(r'(?m)^(\s*)\(\*(DAT_[0-9a-f]{8})\)\(', r'\1(*(code*)\2)(', text)      # a call through a global function pointer
    text = re.sub(r'(?<![A-Za-z0-9_])_((?:param|local)_[0-9a-f]+)(?![A-Za-z0-9_])', lambda m: m.group(1), text)      # Ghidra's '_x' alias of a variable of another size: the variable itself
    text = text.replace('stack0x00000005', 'native_s5')      # a stack slot holding the upper bytes of a parameter: one static slot is enough
    text = re.sub(r'(?m)^(\s*)(\w+) = \(char  \[4\]\)(.*);$', r'\1*(unsigned*)\2 = (unsigned)(\3);', text)      # 4-byte char array locals assigned an int
    if os.environ.get('RUNAWAY_DBGPATCH'): text = text.replace('if (param_1 <= param_2) {\n    __itoa', 'if (param_1 <= param_2) { native_gdbg(param_1, param_2);\n    __itoa')
    text = text.replace('FUN_00592880(local_28);', 'native_ceil(dVar1);').replace('FUN_00592880(local_38);', 'native_ceil(dVar1);').replace('FUN_00592880();', 'native_ceil((double)local_2c);')      # the decompiler lost the argument (a double passed on the x87 stack)
    text = re.sub(r'(?m)^(?:static )?[A-Za-z_][A-Za-z_0-9]*(?: ?\*)*(?: __\w+)?[ \r]*\n(FUN_[0-9a-f]{8})\(', lambda m: 'int ' + m.group(1) + '(', text)      # long headers: the return type alone on the previous line
    text = re.sub(r'(?m)^(?!int FUN_)(?:static )?[A-Za-z_][A-Za-z_0-9]*(?: ?\*)* +(?:__\w+ )?(FUN_[0-9a-f]{8})\(', lambda m: 'int ' + m.group(1) + '(', text)      # the label-list functions keep their own return type: one convention for all
    text = re.sub(r'(?m)^(?:static )?[A-Za-z_][A-Za-z_0-9]*(?: ?\*)*(?: __\w+)?[ \r]*\n(?=int FUN_[0-9a-f]{8}\()', '', text)      # a return type left alone on the line above the (already converted) header
    if GAMEID == 'runaway1': text = re.sub(r'(?ms)^// Library Function.*?(?=^int FUN_|\Z)', '', text)      # the CRT's own named functions (float math, printf internals): the compiler's runtime provides them
    if GAMEID != 'runaway1':      # the long-double CRT helpers return through a hidden pointer: Ghidra writes the type with a pointer-to-array syntax
        text = re.sub(r'(?m)^undefined1 \(\*\) \[\d+\] (?:__\w+)?[ \r]*\n?(FUN_[0-9a-f]{8})\(', r'int \1(', text)
        text = text.replace('undefined1 (*__return_storage_ptr__) [10]', 'int __return_storage_ptr__')
    bad = failing()
    hp = ROOT + '/native/native_hand.c' if GAMEID == 'runaway1' else '/nonexistent'; hand = set(re.findall(r'(?m)^(?:int |NAKED_JMP\(|// hand: )(FUN_[0-9a-f]{8})', open(hp).read())) | {'FUN_005929c0', 'FUN_00592880'} if os.path.exists(hp) else set()      # hand-written replacements
    bad = bad | hand
    if os.environ.get('RUNAWAY_COMPILE_FILE') is not None:      # bisecting a bad recompiled function: only the names listed in this file stay compiled, all others run as the original code
        _only = set(open(os.environ['RUNAWAY_COMPILE_FILE']).read().split()) if os.path.exists(os.environ['RUNAWAY_COMPILE_FILE']) else set()
        bad = bad | {n for n in set(re.findall(r'(?m)^int (FUN_[0-9a-f]{8})\(', text)) if n not in _only}
    if GAMEID != 'runaway1':      # functions Ghidra could not decompile have no body: they run as the original code
        _dc = open(ROOT + '/data/pid/decomp.c', encoding='latin1').read() + open(ROOT + '/data/pid/decomp_labs.c', encoding='latin1').read()
        bad = bad | set(re.findall(r'(?m)^// ==== (FUN_[0-9a-f]{8}) @ [0-9a-f]+\r?\n// decompile failed', _dc))
        bad = bad | set(re.findall(r'(?m)^(?:undefined1 \(\*\) \[\d+\][^\n]*\n)?(?:undefined1 \(\*\) \[\d+\] )?(FUN_[0-9a-f]{8})\(undefined1 \(\*__return_storage_ptr__\)', _dc)) | set(re.findall(r'(?m)^undefined1 \(\*\) \[\d+\] (?:__\w+ )?(FUN_[0-9a-f]{8})\(', _dc))      # long double helpers (hidden return pointer)
    if GAMEID != 'runaway1':      # the C runtime stays the original machine code (its locks, heap and startup state live in the original data)
        _cs = int(os.environ.get('RUNAWAY_CRT_START', '0x5b4000'), 16)
        bad = bad | {n for n in set(re.findall(r'(?m)^int (FUN_[0-9a-f]{8})\(', text)) if int(n[4:], 16) >= _cs}
    multi = set(re.findall(r'(?m)^int (FUN_[0-9a-f]{8})\([^;{]*\)\s*$', text))      # functions that get a real (multi-line) definition: a one-liner stub of the same name would collide
    oneliner = re.compile(r'^int (FUN_[0-9a-f]{8})\(\)\s*\{.*\}\s*$')
    lines = text.split(chr(10)); out = []; i = 0; nproto = ndef = 0; seen = set()
    while i < len(lines):
        l = lines[i]
        om = oneliner.match(l)
        if om and (om.group(1) in bad or om.group(1) in multi): i += 1; continue      # replaced by a real definition or by the logging stub
        if not re.match(r'^int FUN_[0-9a-f]{8}\(', l): out.append(l); i += 1; continue
        j = i; txt = l
        while txt.count('(') - txt.count(')') > 0 and j + 1 < len(lines): j += 1; txt += ' ' + lines[j].strip()
        m = re.match(r'^int (FUN_[0-9a-f]{8})\((.*)\)\s*(;?)\s*$', txt)
        if not m: out.extend(lines[i:j + 1]); i = j + 1; continue
        name, params, semi = m.group(1), m.group(2).strip(), m.group(3)
        if not semi and name in seen:      # the same function came twice (label and function lists): keep the first
            depth = 0; started = False; j += 1
            while j < len(lines):
                if j > i + 1 and re.match(r'^int (?:__stdcall )?FUN_[0-9a-f]{8}\(', lines[j]): j -= 1; break
                depth += lines[j].count('{') - lines[j].count('}'); started = started or '{' in lines[j]
                if started and depth <= 0: break
                j += 1
            i = j + 1; continue
        if not semi: seen.add(name)
        if not semi and name in bad:      # does not compile as decompiled (lost registers / stack arguments): a stub that says when the game needs it
            depth = 0; started = False; j2 = j
            while j2 < len(lines):
                if j2 > j and re.match(r'^int (?:__stdcall )?FUN_[0-9a-f]{8}\(', lines[j2]): j2 -= 1; break      # unbalanced braces in a body (strings, labels): never run into the next function
                depth += lines[j2].count('{') - lines[j2].count('}'); started = started or '{' in lines[j2]
                if started and depth <= 0: break
                j2 += 1
            if name not in hand: out.append('int %s() { return native_unimplemented(0x%s, "%s"); }' % (name, name[4:], name)); ndef += 1
            i = j2 + 1; continue
        if semi: out.append('int %s();' % name); nproto += 1
        elif params in ('', 'void'): out.append('int %s()' % name); ndef += 1
        else:
            ps = split_params(params); names = [pname(p) for p in ps]
            if None in names: out.extend(lines[i:j + 1]); i = j + 1; continue
            out.append('int %s(%s)' % (name, ','.join(names)))
            out.append(' '.join(p.rstrip() + ';' for p in ps)); ndef += 1
        i = j + 1
    res = chr(10).join(out).replace('FUN_005929c0' if GAMEID == 'runaway1' else '@@', 'native_floor').replace('FUN_00592880' if GAMEID == 'runaway1' else '@@', 'native_ceil').replace('__ftol()', 'native_ftol()');  res = re.sub(r'__ftol\((?!\))', 'native_ftolv(', res)      # x87 results travel in ST0 (see native_hand.c)
    import json as _j      # globals the exe reads with x87 loads are floats/doubles whatever Ghidra typed them (undefined4 = the bit pattern): read them as such
    _xt = _j.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'data', 'pid', 'x87_types.json')))
    _xm = {k[2:].zfill(8): v[0] for k, v in _xt.items()}
    res = re.sub(r'(?<![\w*&])(?<!#define )(_?DAT_([0-9a-f]{8}))\b(?!\s*=[^=])', lambda m: ('(*(%s*)&%s)' % (_xm[m.group(2)], m.group(1))) if m.group(2) in _xm else m.group(0), res)
    defs = sorted(set(re.findall(r'(?m)^int (FUN_[0-9a-f]{8})\([^;]*$', res)) | set(re.findall(r'(?m)^int (FUN_[0-9a-f]{8})\(\)\s*\{', res)) | hand)
    defs = [d for d in defs if 0x401000 <= int(d[4:], 16) < int(os.environ.get('RUNAWAY_CODE_END', '0x5b0000'), 16) and d != "FUN_00592bc2"]      # the C runtime pow: its callers are original code, leave it alone
    if os.environ.get('NATIVE_TRAMP_ALL') is None:      # a function that was not compiled faithfully (stub, fragment of another function) keeps its ORIGINAL code, so original callers still work
        sys.path.insert(0, GEN); import gen_diff as _gd
        frag0 = _gd.fragments(res); defs = [d for d in defs if (d not in bad or d in hand) and d not in frag0]
        alldefs0 = list(defs)
        jt = _gd.jump_targets(); jx = sorted(d for d in defs if d not in hand and int(d[4:], 16) in jt and d not in STDCALL); defs = [d for d in defs if d not in set(jx)]; print('no trampoline (jump targets from other code):', len(jx), jx[:12])
    alldefs = list(alldefs0) if 'alldefs0' in dir() else list(defs)
    if os.environ.get('NATIVE_DIFF'):      # differential tests: code fragments (shared tails of the original functions) keep their original code, so that the original functions run unchanged
        sys.path.insert(0, GEN); import gen_diff
        frag = gen_diff.fragments(res); defs = [d for d in defs if d not in frag]      # a few names are not addresses (compiler-generated)
    open(BUILD + '/native_tramp.inc', 'w').write('/* generated: an original address -> our function (the original data holds pointers into the original code) */' + chr(10) + 'static const struct { unsigned a; void* f; } native_tramp[] = {' + chr(10) + ''.join('{0x%s, (void*)%s},' % (d[4:], {'FUN_005929c0': 'native_floor', 'FUN_00592880': 'native_ceil'}.get(d, d)) + chr(10) for d in defs) + '{0, 0}};' + chr(10))
    open(BUILD + '/native_addr.inc', 'w').write('static const struct { unsigned a; void* f; } native_addr[] = {' + chr(10) + ''.join('{0x%s, (void*)%s},' % (d[4:], {'FUN_005929c0': 'native_floor', 'FUN_00592880': 'native_ceil'}.get(d, d)) + chr(10) for d in alldefs) + '{0, 0}};' + chr(10))
    for rx, rep in FIXUPS: res = re.sub(rx, rep, res)
    res = apply_funcfix(res)
    res = apply_gptr(res)
    for h in HITS:      # call tracing for debugging: the first calls of these functions are logged (native_hit)
        res = re.sub(r'(?m)^(int (?:__stdcall )?' + h + r'\([^)]*\)\n(?:[^\n]*;\n)*\n\{\n)', lambda m: m.group(1) + '  native_hit("' + h + '");' + chr(10), res, count=1)
    for old, new in GLOBALFIX: res = res.replace(old, new)
    if GAMEID != 'runaway1' and os.path.exists(ROOT + '/seed/' + GAMEID + '/text_fixes.txt'):      # per-game literal replacements (old<TAB>new): constants Ghidra took for function addresses, etc.
        for _l in open(ROOT + '/seed/' + GAMEID + '/text_fixes.txt', encoding='utf-8'):
            if _l.strip() and not _l.startswith('#'):
                _o, _n = _l.rstrip(chr(10)).split(chr(9))
                if _o not in res: print('text fix not found:', _o)
                res = res.replace(_o, _n)
    if GAMEID != 'runaway1' and os.path.exists(ROOT + '/seed/' + GAMEID + '/touch_hooks.txt'):      # the touch layer's hooks (regex<TAB>replacement), see native/r2_touch.c
        for _l in open(ROOT + '/seed/' + GAMEID + '/touch_hooks.txt', encoding='utf-8'):
            if _l.strip() and not _l.startswith('#'):
                _o, _n = _l.rstrip(chr(10)).split(chr(9)); res, _k = re.subn(_o, _n, res)
                print('touch hook', _k, 'x', _n)
    for _l in (open(GEN + '/global_type_fixes.txt') if GAMEID == 'runaway1' else []):      # the globals defined in the generated C itself (not in globals.h)
        _l = _l.split('#')[0].split()
        if len(_l) == 2: res = re.sub(r'(?m)^(#define DAT_00%s \(\*\()[a-z0-9_ *]+(\*\)0x00%s\))' % (_l[0], _l[0]), r'\g<1>%s\g<2>' % _l[1], res)
    sys.path.insert(0, GEN); import narrow_stores; res, nw = narrow_stores.fix(res); print('stores widened to the original width:', nw)
    res = res.replace('int FUN_0040ca90()' + chr(10), 'int FUN_0040ca90(a1,a2,a3,a4,a5)' + chr(10) + 'int a1,a2,a3,a4,a5;' + chr(10))
    for nm in STDCALL: res = res.replace('int %s(' % nm, 'int __stdcall %s(' % nm)
    res = res.replace('int __stdcall FUN_0040ca90(a1', 'int __stdcall FUN_0040ca90(a1')      # callbacks called by Windows
    res = re.sub(r'(?m)^[A-Za-z_][A-Za-z_0-9 *]*\n(?:/\*[^\n]*\*/\n|\n)*(?=int (?:__stdcall )?FUN_)', '', res)      # a return type left alone above a header (typed line + comments)
    res = res.replace('timeSetEvent(10,0,FUN_0040ca90', 'timeSetEvent(native_period(),0,FUN_0040ca90')      # RUNAWAY_SPEED (native_hand.c)
    res = float_com(float_args(res))
    res = stack_frames(res)
    sys.path.insert(0, GEN); import gen_diff      # functions with implicit x87 values (__ftol() without argument) run as ORIGINAL machine code for now
    ftol = [m.group(1) for m in re.finditer(r'(?ms)^int (?:__stdcall )?(FUN_[0-9a-f]{8})\([^)]*\)\n(?:(?!^int (?:__stdcall )?FUN_).)*?native_ftol\(\)', res)]
    ftol = sorted(set(ftol) - set(FUNCFIX))
    ftol = sorted(set(ftol) | {m.group(1) for m in re.finditer(r'(?m)^int (?:__stdcall )?(FUN_[0-9a-f]{8})\(', res) if GAMEID == 'runaway1' and 0x409000 <= int(m.group(1)[4:], 16) < 0x40bc00 and m.group(1) not in ('FUN_00408e70', 'FUN_0040a500') and m.group(1)[4:] not in SOUND_PORTED})      # the sound module (streaming, captions, effects): original code
    if GAMEID != 'runaway1': ftol = sorted(set(ftol) | {n for n in bad if re.match(r'FUN_[0-9a-f]{8}$', n)})      # the functions that do not compile run as the original machine code
    of = ROOT + '/native/original.txt'      # extra functions run as original machine code (debugging / bisecting aid): one name per line
    if os.path.exists(of): ftol = sorted(set(ftol) | {l.split()[0] for l in open(of).read().splitlines() if l.strip() and not l.startswith('#')})
    _dec = open(ROOT + '/data/pid/decomp.c', encoding='latin1').read() + open(ROOT + '/data/pid/decomp_labs.c', encoding='latin1').read()
    frag1 = gen_diff.fragments(res); stubn = sorted(n for n in bad if n not in hand and n not in frag1 and n not in ftol and re.match(r'FUN_[0-9a-f]{8}$', n) and 0x402000 <= int(n[4:], 16) < 0x5a0000)
    if GAMEID != 'runaway1':      # a function whose body uses registers/stack of its caller is original code too, unless it is only a label of another function
        labnames = set(re.findall(r'(?m)^// ==== (FUN_[0-9a-f]{8}) @', open(ROOT + '/data/pid/decomp_labs.c', encoding='latin1').read()))
        ftol = sorted(set(ftol) | (set(frag1) - labnames)); frag1 = set(frag1) & labnames
    res, stub_done, stub_skipped = gen_diff.keep_original_stubs(res, [], _dec)      # every real function is compiled now; what is left in failing.txt are label fragments and hand-written ones
    print('failing.txt names without a stub:', len(stubn))
    na, odd = gen_diff.adapters([d for d in defs if d not in STDCALL], _dec); print('calling-convention thunks:', na, '| convention doubted:', len(odd), odd[:20])
    res, nk = gen_diff.keep_original(res, [f for f in ftol if f not in frag1], _dec, extra=stub_done)      # label fragments are not functions: nothing to keep; print('kept as original code:', nk, '+ stubs run as original:', len(stub_done), '| stubs without fallback:', len(stub_skipped))
    if gen_diff.NOPFX:      # called directly at their original address: a trampoline there would send the call back to the wrapper
        _tp = BUILD + '/native_tramp.inc'; _t = open(_tp).read().split(chr(10)); _drop = {'{0x' + n[4:] + ',' for n in gen_diff.NOPFX}
        open(_tp, 'w').write(chr(10).join(l for l in _t if not any(l.startswith(d) for d in _drop)))
        print('no trampoline for', len(gen_diff.NOPFX), 'originals kept in place')
    if os.environ.get('NATIVE_DIFF'):
        sys.path.insert(0, GEN); import gen_diff
        res, nd = gen_diff.diff_wrap(res, open(ROOT + '/data/pid/decomp.c', encoding='latin1').read() + open(ROOT + '/data/pid/decomp_labs.c', encoding='latin1').read()); print('diff wrappers:', nd)
    res = re.sub(r'(?m)^(\s+)([A-Za-z0-9_]+(?: \*+)?) ?((?:extraout_|in_|unaff_)[A-Za-z0-9_]*);$', lambda m: m.group(1) + m.group(2) + ' ' + m.group(3) + ' = 0;', res)      # register leftovers read after a call/at entry: zero instead of stack garbage (e.g. CONCAT31(extraout_var, al) built a 0xfe11 table index)
    dp = ROOT + ('/native/drop_recompiled.txt' if GAMEID == 'runaway1' else '/seed/' + GAMEID + '/drop_recompiled.txt')      # copies of kept-original functions ("_recompiled", only for the diff test) that do not compile: removed
    if os.path.exists(dp):
        drop = set(open(dp).read().split()); L = res.split(chr(10)); keep = []; i = 0
        while i < len(L):
            m = re.match(r'^int (FUN_[0-9a-f]{8}_recompiled)\(', L[i])
            if m and m.group(1) in drop and not L[i].rstrip().endswith(';'):
                depth = 0; started = False
                while i < len(L):
                    depth += L[i].count('{') - L[i].count('}'); started = started or '{' in L[i]; i += 1
                    if started and depth <= 0: break
                continue
            keep.append(L[i]); i += 1
        res = chr(10).join(keep)
    names = sorted(set(re.findall(r'(?<![A-Za-z0-9_])((?:thunk_)?FUN_[0-9a-f]{8})', res)))      # a prototype for every function name, so that use before definition compiles
    protos = chr(10).join(('int __stdcall %s();' if n in STDCALL else 'int %s();') % n for n in names)
    res = protos + chr(10) + res
    return res, nproto, ndef
if __name__ == '__main__':
    t = gen_all(); res, np_, nd = convert(t)
    res, _n = re.subn(r'\(\*\*\(code \*\*\)\(\*\(int\*\)\(\(int \*\)DAT_007a3d44\) \+ 0x1c\)\)(?=\s*\()', 'touch_front', res); print('copies straight to the screen hooked: %d' % _n)      # native_touch.c
    _dd = r'(?:\(\(int \*\)DAT_0074fd00\)|DAT_0074fd00)'      # the scaled screen (native_touch.c): the display mode, the front surface and the back buffer go through our own functions
    res, _n1 = re.subn(r'\(\*\*\(code \*\*\)\(\*\(int\*\)' + _dd + r' \+ 0x54\)\)\(' + _dd + r',0x400,0x300,(0x[0-9a-f]+),0,0\)', r'touch_setmode(\1)', res)
    res, _n2 = re.subn(r'\(\*\*\(code \*\*\)\(\*\(int\*\)DAT_0074fd00 \+ 0x18\)\)\(DAT_0074fd00,&DAT_00a27f00,&DAT_007a3d44,0\)', 'touch_create_front()', res)
    res, _n3 = re.subn(r'\(\*\*\(code \*\*\)\(\*\(int\*\)DAT_007a3d44 \+ 0x30\)\)\(DAT_007a3d44,native_caps,&DAT_0074f498\)', 'touch_attached(native_caps)', res)
    print('scaled screen hooks: mode %d, front %d, back %d' % (_n1, _n2, _n3))
    # hidden test mode (RUNAWAY_HIDDEN, native_touch.c): no exclusive screen, no maximised window
    res, _n4 = re.subn(r'\(\*\*\(code \*\*\)\(\*\(int\*\)' + _dd + r' \+ 0x50\)\)\(' + _dd + r',DAT_007fe610,0x11\)', 'touch_coop(0x11)', res)
    res, _n5 = re.subn(r'ShowWindow\(DAT_007fe610,3\)', 'touch_show()', res)
    res, _n6 = re.subn(r'\(\*\*\(code \*\*\)\(\*\(int\*\)\(\(int \*\)DAT_0074fd00\) \+ 0x18\)\)\(\(\(int \*\)DAT_0074fd00\),&DAT_00a27f00,&DAT_007a3d44,0\)', 'touch_probe_front()', res)
    print('hidden mode hooks: coop %d, show %d, probe %d' % (_n4, _n5, _n6))
    open(BUILD + '/native_all.inc', 'w', encoding='latin1').write(res)
    print('prototypes %d, definitions %d -> build/native_all.inc' % (np_, nd))

# globals whose type in build/globals.h contradicts the original code (gen/global_type_fixes.txt)
_gh = BUILD + '/globals.h'; _t = open(_gh, encoding='latin1').read(); _n = 0
for _l in open(GEN + '/global_type_fixes.txt' if GAMEID == 'runaway1' else ROOT + '/seed/' + GAMEID + '/global_type_fixes.txt') if (GAMEID == 'runaway1' or os.path.exists(ROOT + '/seed/' + GAMEID + '/global_type_fixes.txt')) else []:
    _l = _l.split('#')[0].split()
    if len(_l) == 2:
        _a = _l[0] if GAMEID != 'runaway1' else '00' + _l[0]
        _t, _k = re.subn(r'(#define DAT_%s \(\*\()[a-z0-9_ *]+(\*\)0x%s\))' % (_a, _a), r'\g<1>%s\g<2>' % _l[1], _t); _n += _k
open(_gh, 'w', encoding='latin1').write(_t); print('global type fixes applied:', _n)

# PTR_LAB_x_n_ADDR: four bytes of data the decompiler took for a pointer (often the end of a caption, "OTE" in "SIEGE DU PILOTE"): read the memory, not the guess
_eh = BUILD + '/extra.h'; _t = open(_eh, encoding='latin1').read()
_re = r'(?m)^#define (PTR_LAB_[0-9a-f]{8}_[0-9]_([0-9a-f]{8})) \(\(void\*\)0x[0-9a-f]+\)$'
_t, _n = re.subn(_re, lambda m: '' if ('#define %s (*(void**)' % m.group(1)) in _t else '#define %s (*(void**)0x%s)' % m.group(1, 2), _t)
open(_eh, 'w', encoding='latin1').write(_t); print('text taken for pointers:', _n)
