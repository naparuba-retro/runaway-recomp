import os as _os; ROOT = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))).replace(chr(92), '/'); BUILD = ROOT + '/build'; DATA = ROOT + '/data'; GEN = ROOT + '/gen'; SRC = ROOT + '/src'; GAME = 'C:/Games/Runaway - A Road Adventure'
"""Generate handlers_gen.inc: the recompiled object handlers (non-blocking ones) of every scene, the handler
table, per-scene room offsets and the per-chapter inventory item names.
Handlers call FUN_004139b0 (speak) and FUN_004107e0 (pick up an item); game_test.c provides recording versions."""
import json, re, os, struct
os.chdir(BUILD)
names = json.load(open('fnames.json')); idx = {n: i for i, n in enumerate(names)}
src = {n: open('fn/f%04d.c' % i, encoding='latin1').read() for n, i in idx.items()}
labs = open(DATA + '/decomp_labs.c', encoding='latin1').read()
lp = re.split(r'\n// ==== (FUN_[0-9a-f]+) @ ([0-9a-f]+)\n', labs)
body = {}
for i in range(1, len(lp), 3): body[lp[i]] = lp[i + 2]
for n, t in src.items(): body[n] = t.split('\n', 1)[1] if t.startswith('#include') else t
events = json.load(open('events.json'))
gl = open('globals.h', encoding='latin1').read()
elem = {m.group(1): m.group(2) for m in re.finditer(r'#define (DAT_[0-9a-f]{8}) \(\*\((.+?)(?:\(\*\)\[65536\]|\*)\)', gl)}

BS = chr(92)
def _mouth_sets(t):
    """FUN_0043b060(handle, n, &rects, &starts, &ends, &DAT_0092f320): the decompiler shows the three tables as consecutive scalar locals (local_30, local_2c ...: ascending
    addresses). A recompiled function does not keep them contiguous, so copy the values into real arrays first."""
    decl = set(re.findall(r'(?:undefined\d?|u?int|short|char|byte|ushort) +(local_[0-9a-f]+)', t))
    def seq(name, count):
        off = int(name[6:], 16); out = []
        for k in range(count):
            nm = 'local_%x' % (off - 4 * k)
            out.append(nm if (nm in decl or not decl) else '0')
        return out
    def rep(m):
        h, n, a, b, c = m.group(1), int(m.group(2), 16), m.group(3), m.group(4), m.group(5)
        st = []
        for i, v in enumerate(seq(a, 4 * n)): st.append('_r[%d] = %s;' % (i, v))
        for i, v in enumerate(seq(b, n)): st.append('_s[%d] = %s;' % (i, v))
        for i, v in enumerate(seq(c, n)): st.append('_e[%d] = %s;' % (i, v))
        return '{ int _r[64], _s[16], _e[16]; ' + ' '.join(st) + ' FUN_0043b060(' + h + ',' + str(n) + ',(int)_r,(int)_s,(int)_e,(int)&DAT_0092f320); }'
    return re.sub(r'FUN_0043b060\((\w+),(0x[0-9a-f]+|\d+),&(local_[0-9a-f]+),&(local_[0-9a-f]+),&(local_[0-9a-f]+),&DAT_0092f320\);', lambda m: rep(m) , t)

def patch(t):
    t = _mouth_sets(t)
    t = re.sub(r'(?<![A-Za-z0-9])_param_2', 'param_2', t)      # Ghidra's alias of the argument slot reused as a loop counter
    t = t.replace('DAT_00a34c90 = DAT_00951588 + 0x4b000;', 'DAT_00a34c90 = DAT_00951588 + 0x4b000 * 4;').replace('DAT_005d4fb4 = DAT_00951588 + 0x13b000;', 'DAT_005d4fb4 = DAT_00951588 + 0x13b000 * 4;')      # the original adds to an undefined4 pointer: dword steps
    t = re.sub(r'\(&(DAT_[0-9a-f]{8})\)\[', lambda m: '((%s*)&%s)[' % (elem.get(m.group(1), 'undefined4'), m.group(1)), t)
    t = re.sub(r'&LAB_([0-9a-f]{8})', r'((void*)0x\1)', t)
    t = re.sub(BS + '(' + BS + '*(_?DAT_[0-9a-f]{8})' + BS + ')' + BS + '(' + BS + ')', lambda m: '((void(*)())' + m.group(1) + ')()', t)   # call through a pointer global
    def _part(m):
        sz = int(m.group(3)); ty = {1: 'unsigned char', 2: 'unsigned short', 4: 'unsigned int'}.get(sz, 'unsigned char')
        return '(*(%s*)((char*)&%s+%s))' % (ty, m.group(1), m.group(2))
    t = re.sub('(_?DAT_[0-9a-f]{8})' + BS + '._' + '(' + BS + 'd+)_(' + BS + 'd+)_', _part, t)
    t = re.sub(r'goto (LAB_[0-9a-f]{8})', r'goto L_\1', t)
    t = re.sub(r'(?m)^(\s*)(LAB_[0-9a-f]{8}):\s*$', r'\1L_\2:;', t)
    t = re.sub(r'\(\*\*\(code \*\*\)\(\*DAT_[0-9a-f]{8} \+ 0x[0-9a-f]+\)\)\(', 'com_call(', t)      # DirectDraw/COM method calls: no-ops (see game_test.c)
    t = re.sub(r'((?:local_|param_|[uib]Var|[uib]Stack_|uStack_)\w*)\._([0-3])_2_', lambda m: '(*(unsigned short*)((char*)&%s+%s))' % (m.group(1), m.group(2)), t)
    t = re.sub(r'((?:local_|param_|[uib]Var|[uib]Stack_|uStack_)\w*)\._([0-3])_1_', lambda m: '(*(unsigned char*)((char*)&%s+%s))' % (m.group(1), m.group(2)), t)      # partial fields of local variables
    return t


excl = set(); defined = set(); SPECIAL = set(); inits = set(); STATEFNS = set()
def _nothunks(t):      # Ghidra's thunk_FUN_x functions (a jump to FUN_x, shown with the whole body of FUN_x): calls go to FUN_x itself, the thunk blocks are dropped
    t = re.sub(r'(?s)// ==== thunk_FUN_[0-9a-f]{8} @ [0-9a-f]+\r?\n.*?(?=\r?\n// ==== )', '', t)
    return re.sub(r'\bthunk_(FUN_[0-9a-f]{8})\b', r'\1', t)
_fp = re.split(r'(?m)^// ==== (FUN_[0-9a-f]+) @ [0-9a-f]+$', _nothunks(open(DATA + '/decomp.c', encoding='latin1').read()))
FULLBODY = {_fp[k]: _fp[k + 1] for k in range(1, len(_fp) - 1, 2)}
_labs = _nothunks(open(DATA + '/decomp_labs.c', encoding='latin1').read())
_lp = re.split(chr(10) + r'// ==== (FUN_[0-9a-f]+) @ [0-9a-f]+' + chr(10), _labs)
for _i in range(1, len(_lp) - 1, 2): FULLBODY.setdefault(_lp[_i], _lp[_i + 1])
for _f in FULLBODY: body[_f] = FULLBODY[_f]
# C runtime functions (MSVC6 debug CRT, all cdecl) that the decompiler took for __thiscall/__fastcall because they read ECX: the register is not an argument,
# so every call site loses its first argument (FUN_005b61d0 = fread(buf, size, count, stream) was called with 5 arguments)
_crtcc = set()
for _f, _t in FULLBODY.items():
    if re.fullmatch(r'FUN_[0-9a-f]{8}', _f) and int(_f[4:], 16) >= int(os.environ.get('RUNAWAY_CRT_START', '0x5b4000'), 16) and re.search(r'__(?:thiscall|fastcall)\s*\n?' + _f + r'\(', _t[:400]): _crtcc.add(_f)
def _dropfirst(t):
    out = []; pos = 0
    for m in re.finditer(r'\b(' + '|'.join(sorted(_crtcc)) + r')\(', t):
        if m.start() < pos: continue
        i = m.end(); d = 1; j = i
        while j < len(t) and d:
            d += (t[j] == '(') - (t[j] == ')'); j += 1
        args = t[i:j - 1]; k = 0; d = 0
        while k < len(args) and not (args[k] == ',' and d == 0):
            d += (args[k] == '(') - (args[k] == ')'); k += 1
        out.append(t[pos:i]); out.append(args[k + 1:].lstrip() if k < len(args) else ''); out.append(')'); pos = j
    out.append(t[pos:]); return ''.join(out)
if _crtcc and os.environ.get('RUNAWAY_GAMEID', 'runaway1') != 'runaway1':
    for _f in list(body):
        if not re.fullmatch(r'FUN_[0-9a-f]{8}', _f) or int(_f[4:], 16) < int(os.environ.get('RUNAWAY_CRT_START', '0x5b4000'), 16): body[_f] = _dropfirst(body[_f])
funcs = sorted(f for f in FULLBODY if re.search(r'(?m)^(?:[A-Za-z_][A-Za-z_0-9 *]*\s+)?' + f + chr(92) + '(', body[f]))
calls = set()
for h in funcs: calls |= set(re.findall(r'\bFUN_[0-9a-f]{8}\b', body[h]))
stubs = sorted(calls - set(funcs))
def conv(h):
    t = patch(body[h].strip(chr(10)))
    return re.sub(r'^[A-Za-z_][A-Za-z_0-9 *]*?[ *](?:__(?:fastcall|stdcall|cdecl|thiscall) )?(' + h + r')\(', r'int \1(', t, count=1, flags=re.M)      # any return type or calling convention: the generator works with int
out = ['/* generated by gen_handlers_generic.py */']
known = set(re.findall(r'#define (\w+)', gl)) | set(re.findall(r'#define (\w+)', open('extra.h', encoding='latin1').read()))
alltext = chr(10).join(body[h] for h in funcs)
missing = sorted(set(re.findall(BS + 'b_?DAT_[0-9a-f]{8}' + BS + 'b', alltext)) - known)
for nme in missing:
    byte = re.search(re.escape(nme) + r" (?:==|!=|=) '", alltext) is not None
    out.append('#define %s (*(%s*)0x%s)' % (nme, 'undefined1' if byte else 'undefined4', nme[-8:]))
out += ['#define %s (*(undefined4*)0x%s)' % (n, n[-8:]) for n in sorted(set(re.findall(BS + 'bram0x[0-9a-f]{8}' + BS + 'b', alltext)))]      # Ghidra's name for memory it has no symbol for
out += ['int %s(){return 0;}' % t for t in sorted(set(re.findall('thunk_FUN_[0-9a-f]{8}', alltext)))]
out += ['int %s(){return 0;}' % st for st in stubs]
for h in funcs:
    m = re.search(r'^(?:void|int) (FUN_[0-9a-f]{8})\(([^)]*)\)', body[h], re.M)
    if m: out.append('int %s(%s);' % (m.group(1), m.group(2)))
for h in funcs: out.append(conv(h))
out.append('static const struct { const char* tag; int code; int (*fn)(void); } g_handlers[]={ {0,0,0} };')
open('handlers_gen.inc', 'w', encoding='latin1').write(chr(10).join(out) + chr(10))
open('savevars_gen.inc', 'w').write('static const struct { unsigned addr; unsigned char size; } g_savevars[] = {{0,0}};' + chr(10))
print('generic: %d functions, %d stubs' % (len(funcs), len(stubs)))
