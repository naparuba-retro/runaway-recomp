"""pidtext.py: the decompiled text the generators read (data/pid/decomp.c, decomp_labs.c) = Ghidra's export (decomp_sigs3.c) split by seed/lab_addrs.txt
+ our hand corrections, seed/hand_fixes.json.
  python -I tools/rebuild/pidtext.py make  SIGS3 CUR_DECOMP CUR_LABS DELTA     (record the differences between Ghidra's text and a corrected working copy)
  python -I tools/rebuild/pidtext.py apply SIGS3 LAB_ADDRS DELTA OUT_DECOMP OUT_LABS
The delta does not carry the game's code: for each corrected function, the hash of Ghidra's text and the operations that rebuild the corrected
text: [start, count] = copy these tokens of Ghidra's text (the user's own export), a string = the characters we wrote."""
import hashlib, json, re, sys

HDR = re.compile(r'(?m)^// ==== (\S+) @ (\w+)\n')
TOKEN = re.compile(r'\w+|\s+|[^\w\s]')
MIN = 3      # shortest run of tokens searched anywhere in the function

def parse(fn):
    s = open(fn, encoding='latin1').read()      # Ghidra on Windows writes CRLF: read as text, work with LF
    parts = HDR.split(s)
    assert parts[0] == '', 'text before the first function'
    d, order = {}, []
    for i in range(1, len(parts), 3):
        k = (parts[i], parts[i + 1]); d[k] = parts[i + 2]; order.append(k)
    return d, order

def write(fn, d, order):
    with open(fn, 'w', encoding='latin1', newline='') as f:
        for k in order: f.write('// ==== %s @ %s\n' % k + d[k])

def split_order(order, lab_file):
    labs = [l.strip().lstrip('0').lower() for l in open(lab_file) if l.strip()]
    by = {k[1].lstrip('0').lower(): k for k in order}
    labkeys = [by[a] for a in labs]
    ls = set(labkeys)
    return [k for k in order if k not in ls], labkeys

def sha(s): return hashlib.sha256(s.encode('latin1')).hexdigest()

def delta(old, new):
    a = TOKEN.findall(old); b = TOKEN.findall(new)
    at = {}
    for i in range(len(a) - MIN + 1): at.setdefault(tuple(a[i:i + MIN]), []).append(i)
    def run(i, j):
        n = 0
        while i + n < len(a) and j + n < len(b) and a[i + n] == b[j + n]: n += 1
        return n
    ops, lit, j, follow = [], '', 0, 0
    while j < len(b):
        found = [(run(i, j), -abs(i - follow), i) for i in at.get(tuple(b[j:j + MIN]), ())]
        if not found:      # a short run: only near where the previous copy stopped
            found = [(n, -abs(i - follow), i) for i in range(follow, min(follow + 40, len(a))) for n in [run(i, j)] if n >= 2 or (n == 1 and i == follow)]
        if found:
            n, _, i = max(found)
            if lit: ops.append(lit); lit = ''
            ops.append([i, n]); j += n; follow = i + n
        else:
            lit += b[j]; j += 1
    if lit: ops.append(lit)
    return ops

def expand(old, f):
    if sha(old) != f['sha']: raise ValueError("Ghidra's text differs from the one the correction was made on")
    a = TOKEN.findall(old)
    return ''.join(o if isinstance(o, str) else ''.join(a[o[0]:o[0] + o[1]]) for o in f['ops'])

def save_delta(path, base, want, order):
    res = {'%s @ %s' % k: {'sha': sha(base[k]), 'ops': delta(base[k], want[k])} for k in order if base[k] != want[k]}
    with open(path, 'w', encoding='latin1', newline='\n') as out:
        out.write('{\n' + ',\n'.join('%s: %s' % (json.dumps(k), json.dumps(v, separators=(',', ':'))) for k, v in res.items()) + '\n}\n')
    return len(res)

def make(sigs3, cur_main, cur_labs, path):
    base, bo = parse(sigs3); cm, _ = parse(cur_main); cl, _ = parse(cur_labs)
    print('functions changed:', save_delta(path, base, {**cm, **cl}, bo))

def apply(sigs3, lab_addrs, path, out_main, out_labs):
    base, bo = parse(sigs3)
    fixes = json.load(open(path, encoding='latin1'))
    for name, f in fixes.items():
        k = tuple(name.split(' @ '))
        try: base[k] = expand(base[k], f)
        except ValueError as e: sys.exit('%s: %s' % (name, e))
    main, labs = split_order(bo, lab_addrs)
    write(out_main, base, main); write(out_labs, base, labs)
    print('written', len(main), 'functions +', len(labs), 'label functions;', len(fixes), 'with hand fixes')

if __name__ == '__main__':
    c = sys.argv[1]
    if c == 'make': make(*sys.argv[2:6])
    elif c == 'apply': apply(*sys.argv[2:7])
    else: sys.exit(__doc__)
