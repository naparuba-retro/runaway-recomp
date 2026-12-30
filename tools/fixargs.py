"""Recover the stack arguments the decompiler dropped at calls to FUN_0040a200 (kind, vector(3), listener vector(3), volume).
python -I tools/fixargs.py report      count sites per function and check the match
python -I tools/fixargs.py apply       patch data/pid/decomp*.c in place (calls get the 4 missing arguments)"""
import os as _os; _REPO = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))).replace(chr(92), '/')
import pefile, capstone, re, sys, collections, bisect
sys.path.insert(0, (_REPO + '/tools')); import patchtxt
GAME = 'C:/Games/Runaway - A Road Adventure/Runaway.exe'; TARGET = '0x40a200'
pe = pefile.PE(GAME); base = pe.OPTIONAL_HEADER.ImageBase
text = [s for s in pe.sections if s.Name.startswith(b'.text')][0]; tb = text.get_data(); tva = base + text.VirtualAddress
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32); md.skipdata = True
ins = list(md.disasm(tb, tva))
src = open((_REPO + '/data/pid/decomp.c'), encoding='latin1').read() + open((_REPO + '/data/pid/decomp_labs.c'), encoding='latin1').read()
starts = sorted(int(m.group(2), 16) for m in re.finditer(r'// ==== (FUN_\w+) @ ([0-9a-f]{8})', src))
def owner(a): return starts[bisect.bisect_right(starts, a) - 1]
sites = collections.defaultdict(list)
for k, i in enumerate(ins):
    if i.mnemonic == 'call' and i.op_str == TARGET:
        j = k - 1
        while j > k - 60 and not (ins[j].mnemonic == 'sub' and ins[j].op_str == 'esp, 0xc'): j -= 1
        info = {'addr': i.address, 'vol': None, 'kind': None, 'w': False}
        if j > k - 60:
            m = j - 1
            while m > j - 6 and ins[m].mnemonic != 'push': m -= 1
            if ins[m].mnemonic == 'push': info['vol'] = ins[m].op_str
            if info['vol'] == 'edx' and any(x.op_str == 'dword ptr [0x80b484]' for x in ins[j - 6:j]) is not None:
                win = [x for x in ins[j - 40:j]]
                if any('0x8fe93d' in x.op_str for x in win) and any('0x90090091' in x.op_str for x in win): info['vol'] = 'native_vol8fe93d()'
            info['w'] = any('0x80b480' in x.op_str for x in ins[j - 14:k])
        info['kind'] = ins[k - 1].op_str if ins[k - 1].mnemonic == 'push' else None
        sites[owner(i.address)].append(info)
def calls_in(name):
    t = patchtxt.get(name); out = []
    for m in re.finditer(r'FUN_0040a200\(', t):
        d = 1; p = m.end()
        while d:
            c = t[p]; d += (c == '(') - (c == ')'); p += 1
        out.append((m.start(), p, t[m.end():p - 1]))
    return t, out
def num(s):
    try: return int(s, 0)
    except Exception: return None
bad = 0; good = 0; todo = []
for f, lst in sorted(sites.items()):
    name = 'FUN_%08x' % f
    try: t, cs = calls_in(name)
    except Exception as e: print(name, 'no text'); bad += len(lst); continue
    if len(cs) != len(lst): print(name, 'count differs: asm', len(lst), 'text', len(cs)); bad += len(lst); continue
    for a, (s, e, args) in zip(lst, cs):
        k = num(a['kind']) if a['kind'] else None; first = args.split(',')[0].strip(); fk = num(first)
        ok = a['w'] and a['vol'] is not None and re.fullmatch(r'0x[0-9a-f]+|\d+|native_vol8fe93d\(\)', a['vol']) and not (k is not None and fk is not None and k != fk)
        if ok: good += 1; todo.append((name, a, args))
        else: bad += 1; print(name, hex(a['addr']), 'skipped: vol', a['vol'], 'kind asm', a['kind'], 'text', first, 'w', a['w'])
print('sites matched', good, 'skipped', bad)
if sys.argv[1:] == ['apply']:
    byfn = collections.defaultdict(list)
    for name, a, args in todo: byfn[name].append((a, args))
    for name, lst in byfn.items():
        t, cs = calls_in(name)
        if len(cs) != len(sites[int(name[4:], 16)]): continue
        # only patch when every call of the function is patchable (indexes follow the order)
        al = sites[int(name[4:], 16)]; out = t; shift = 0
        for idx, (s, e, args) in enumerate(cs):
            a = al[idx]
            if not any(x[0] is a for x in lst): continue
            new = args + ',DAT_0080b480,DAT_0080b484,DAT_0080b488,' + a['vol']
            out = out[:s + shift + len('FUN_0040a200(')] + new + out[e - 1 + shift:]
            shift += len(new) - len(args)
        patchtxt.patch(name, [], whole=out)
    print('patched', len(byfn), 'functions')
