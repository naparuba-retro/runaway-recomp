"""Assignments the C writes narrower than the original instruction: the decompiled global got a one or two byte type, the machine code stores two or four bytes there.
Found by disassembling each original function and comparing with the generated C.  python -I gen/narrow_stores.py   prints the list; gen_native applies it."""
import os, re, struct, bisect, collections
import capstone, pefile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GAME = 'C:/Games/Runaway - A Road Adventure/Runaway.exe'
WIDTH = {'char': 1, 'byte': 1, 'undefined': 1, 'undefined1': 1, 'uchar': 1, 'bool': 1, 'short': 2, 'ushort': 2, 'undefined2': 2, 'word': 2,
         'int': 4, 'uint': 4, 'undefined4': 4, 'dword': 4, 'float': 4, 'long': 4, 'ulong': 4}


def global_widths():
    out = {}
    for m in re.finditer(r'(?m)^#define (DAT_([0-9a-f]{8})) \(\*\(([a-z0-9_]+)\*\)0x', open(ROOT + '/build/globals.h', encoding='latin1').read()):
        if m.group(3) in WIDTH: out[m.group(1)] = WIDTH[m.group(3)]
    for l in open(ROOT + '/gen/global_type_fixes.txt'):      # applied to globals.h after the C is generated
        l = l.split('#')[0].split()
        if len(l) == 2 and l[1] in WIDTH: out['DAT_00' + l[0][-6:]] = WIDTH[l[1]]
    return out


def original_stores():
    """function start address -> {global address: set of store widths}"""
    funs = sorted({int(m.group(1), 16) for f in ('data/pid/decomp.c', 'data/pid/decomp_labs.c')
                   for m in re.finditer(r'// ==== \S+ @ ([0-9a-f]{8})', open(ROOT + '/' + f, errors='replace').read())})
    pe = pefile.PE(GAME); md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    sec = pe.sections[0]; data = sec.get_data(); base = 0x400000 + sec.VirtualAddress
    cache = {}

    def of(a, end):
        if (a, end) not in cache:
            st = collections.defaultdict(set)
            for i in md.disasm(data[a - base:end - base], a):
                m = re.match(r'(byte|word|dword) ptr \[(0x[0-9a-f]+)\], ', i.op_str)
                if m and i.mnemonic == 'mov': st[int(m.group(2), 16)].add({'byte': 1, 'word': 2, 'dword': 4}[m.group(1)])
            cache[(a, end)] = st
        return cache[(a, end)]

    def stores(a):
        k = bisect.bisect_right(funs, a)
        return of(a, funs[k] if k < len(funs) else base + len(data)) if base <= a < base + len(data) else {}
    return stores


def fix(res, report=None):
    widths = global_widths(); stores = original_stores(); count = 0
    parts = re.split(r'(?m)^(?=int (?:__stdcall )?FUN_[0-9a-f]{8}\()', res)
    for n, body in enumerate(parts):
        head = re.match(r'int (?:__stdcall )?FUN_([0-9a-f]{8})\(', body)
        if not head: continue
        st = stores(int(head.group(1), 16))
        if not st: continue
        locals_ = {m.group(2): m.group(1) for m in re.finditer(r'(?m)^\s+(undefined4|int|uint|undefined2|short|ushort|undefined1|byte|char|undefined)\s+([A-Za-z_]\w*)\s*(?:= 0)?;', body)}

        def repl(m):
            nonlocal count
            indent, name, rhs = m.group(1), m.group(2), m.group(3)
            a = int(name[4:], 16); w = widths.get(name)
            if w is None or w >= 4 or a not in st or max(st[a]) <= w or min(st[a]) <= w: return m.group(0)
            sw = max(st[a])
            if any(re.search(r'DAT_%08x(?![0-9a-f])' % (a + k), body) for k in range(1, sw)) or ('_' + name) in body or (name + '_') in body: return m.group(0)
            # the value must be as wide as the store, else the C has already lost the upper bytes
            r = rhs.strip()
            wide = r.startswith('(*(unsigned*)') or (sw == 2 and r.startswith('(*(unsigned short*)')) or r.startswith('PTR_') or widths.get(r, 0) >= sw or WIDTH.get(locals_.get(r), 0) >= sw or re.fullmatch(r"-?(0x[0-9a-f]+|\d+)", r)
            if not wide:
                if report is not None: report.append(('skipped', head.group(1), name, w, sw, r))
                return m.group(0)
            count += 1
            if report is not None: report.append(('widened', head.group(1), name, w, sw, r))
            return '%s*(unsigned %s*)&%s = %s;' % (indent, 'int' if sw == 4 else 'short', name, rhs)
        parts[n] = re.sub(r'(?m)^(\s+)(DAT_[0-9a-f]{8}) = ([^;\n]+);', repl, body)
    return ''.join(parts), count


if __name__ == '__main__':
    rep = []
    _, c = fix(open(ROOT + '/build/native_all.inc', encoding='latin1').read(), rep)
    k = collections.Counter(r[0] for r in rep)
    print(dict(k), 'functions:', len({r[1] for r in rep if r[0] == 'widened'}))
    for r in [r for r in rep if r[0] == 'widened'][:15]: print(r)
    print('--- skipped (value narrower than the store)')
    for r in [r for r in rep if r[0] == 'skipped'][:25]: print(r)
