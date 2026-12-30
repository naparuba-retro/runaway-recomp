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
def _opt(path, default): return open(path, encoding='latin1').read() if os.path.exists(path) else default      # tables of the old SDL harness: the native build needs none of them
events = json.loads(_opt('events.json', '{}'))
SCENES = _opt('scenes_gen.inc', '')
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

excl = set(open('handler_exclude.txt').read().split()) if os.path.exists('handler_exclude.txt') else set()
CUTSCENES = {'FUN_0043e6e0', 'FUN_0043e880', 'FUN_0043ebd0', 'FUN_0043ee80', 'FUN_0043f130', 'FUN_0043db90', 'FUN_0043d5c0', 'FUN_0043d6d0', 'FUN_0043d830', 'FUN_0044ae60', 'FUN_0044b6d0', 'FUN_0044c410', 'FUN_0044c790', 'FUN_0044e270', 'FUN_0045bcd0', 'FUN_0045bec0', 'FUN_0045c440', 'FUN_0047d0e0', 'FUN_0047d1e0', 'FUN_0047dfa0', 'FUN_0051b750'}   # full cutscenes called from handlers (video + speech + sounds)
# every function that uses the Bink player is a cutscene: compile them all (the player calls themselves are shims)
_bk = re.compile(r'FUN_0043a6a0\(|FUN_0043a840\(|FUN_0043aa20\(|FUN_0043ae80\(|FUN_0043ac00\(')
_dl = open(DATA + '/decomp.c', encoding='latin1').read()
_pp = re.split(chr(10) + r'// ==== (FUN_[0-9a-f]+) @ [0-9a-f]+' + chr(10), _dl)
CUTSCENES |= {_pp[i] for i in range(1, len(_pp) - 1, 2) if _bk.search(_pp[i + 1])} | {'FUN_0044fa50', 'FUN_0044f110', 'FUN_0044f540'}
CUTSCENES |= {'FUN_00450440', 'FUN_004503c0', 'FUN_00416d70'}      # the breathing of the sleeping girl in room 2020: the game's own random frame driver and sprite patch blitters
CUTSCENES |= {'FUN_0044eb30', 'FUN_00526a70', 'FUN_00413650', 'FUN_00413720', 'FUN_00413210', 'FUN_00413290', 'FUN_00413380', 'FUN_00413470', 'FUN_0043d280', 'FUN_0043d460'}      # the mouth of the narrator: shapes per letter, one shape per tick
CUTSCENES |= {'FUN_004365d0', 'FUN_004363f0', 'FUN_004324b0', 'FUN_004362c0', 'FUN_00440000', 'FUN_0043ff20', 'FUN_0043fce0', 'FUN_00440150', 'FUN_00440580', 'FUN_00440610', 'FUN_00440850', 'FUN_0044f5f0', 'FUN_0044f7a0', 'FUN_0044f3d0', 'FUN_0044f580', 'FUN_0043d030', 'FUN_0043d1f0', 'FUN_0043dae0', 'FUN_0040d300', 'FUN_0040ffe0', 'FUN_0040fd30', 'FUN_00412540', 'FUN_00410360', 'FUN_00412570', 'FUN_00412c20'}      # the credits panels of the title sequence
CUTSCENES -= {'FUN_0043a6a0', 'FUN_0043a6e0', 'FUN_0043a720', 'FUN_0043a840', 'FUN_0043aa20', 'FUN_0043ae80', 'FUN_0043ac00'}
SPECIAL = {'FUN_00404e90', 'FUN_00439da0', 'FUN_0043b060', 'FUN_0043b440', 'FUN_0043b360', 'FUN_00401d70', 'FUN_00401ed0', 'FUN_0044ec90', 'FUN_00416e00', 'FUN_00590160', 'FUN_00436300', 'FUN_0043a140', 'FUN_0043cef0', 'FUN_0043aa20', 'FUN_0043a6a0', 'FUN_0043a6e0', 'FUN_0043a840', 'FUN_0043ae80', 'FUN_0043ac00', 'FUN_00454ef0', 'FUN_00468a40', 'FUN_00472650', 'FUN_0048b7c0', 'FUN_00434c20', 'FUN_004505f0', 'FUN_00402610', 'FUN_00402660', 'FUN_00414110', 'FUN_004139b0', 'FUN_004107e0', 'FUN_00409070', 'FUN_00408e70', 'FUN_004073f0', 'FUN_00454d80', 'FUN_00435200', 'FUN_00436170'}
defined = set(re.findall(r'(?m)^int (FUN_[0-9a-f]{8})\(', SCENES)) | {'FUN_0040bf60', 'FUN_00590700', 'FUN_005903c0', 'FUN_0058fef0'}
chosen = {}                                    # (tag, code) -> handler function
for tag, v in events.items():
    for code, e in v['events'].items():
        h = e['handler']
        if h in excl or h not in body or h in defined: continue      # blocking handlers are fine now: they run on the game thread
        if e['lines'] > 300: continue
        if not re.search('^void ' + h + chr(92) + '(void' + chr(92) + ')', body[h], re.M): continue     # only plain (void) handlers fit the table
        chosen[(tag, int(code))] = h
inits = set(json.load(open('inits.json'))) if os.path.exists('inits.json') else set()
_fp = re.split(r'(?m)^// ==== (FUN_[0-9a-f]+) @ [0-9a-f]+$', open(DATA + '/decomp.c', encoding='latin1').read())
FULLBODY = {_fp[k]: _fp[k + 1] for k in range(1, len(_fp) - 1, 2)}
# rooms the main loop dispatches that are not interactive scenes of ours (chapter intros, cutscene rooms): the room function runs as a job
_ml = re.search(r'// ==== FUN_00406450 @ [0-9a-f]+' + chr(10) + r'(.*?)(?=' + chr(10) + r'// ==== )', open(DATA + '/decomp.c', encoding='latin1').read(), re.S).group(1)
_rooms = set()
for _m in re.finditer(r'if \(([^{;]*?)\)\s*\{\s*(FUN_[0-9a-f]{8})\(\);', _ml):
    for _r in re.findall(r'DAT_006f62f8 == (0x[0-9a-f]+|\d+)', _m.group(1)): _rooms.add((int(_r, 0), _m.group(2)))
_mapped = {int(x) for x in re.findall(r'\{(\d+),"[A-Z]\d\d"\}', open('handlers_gen.inc', encoding='latin1').read())} if os.path.exists('handlers_gen.inc') else set()
for _r, _f in _rooms:
    if _f not in body and _f in FULLBODY: body[_f] = FULLBODY[_f]
ROOMFN = sorted((r, f) for r, f in _rooms if r not in _mapped and f in body and f not in excl)
# chapter machinery: per chapter the game fills its global reaction table and its item combination tables, and starts with some items
CHAPTER_INIT = {1: 'FUN_0040f0d0', 2: 'FUN_0040f2c0', 3: 'FUN_0040f5d0', 4: 'FUN_0040f830', 5: 'FUN_0040f980', 6: 'FUN_0040fb40'}
CHAPTER_START = {1: 'FUN_0040f100', 2: 'FUN_0040f2f0', 3: 'FUN_0040f610', 4: 'FUN_0040f860', 5: 'FUN_0040f9b0', 6: 'FUN_0040fb70'}
GLOBAL_TABLE_INITS = ['FUN_00418a00', 'FUN_004195d0', 'FUN_0041aaa0', 'FUN_0041d2d0', 'FUN_0041df20', 'FUN_0041edc0']
_labs = open(DATA + '/decomp_labs.c', encoding='latin1').read()
_lp = re.split(chr(10) + r'// ==== (FUN_[0-9a-f]+) @ [0-9a-f]+' + chr(10), _labs)
for _i in range(1, len(_lp) - 1, 2): FULLBODY.setdefault(_lp[_i], _lp[_i + 1])
CHAPFUNCS = set(CHAPTER_INIT.values()) | set(CHAPTER_START.values()) | {'FUN_00410e20', 'FUN_00410ec0', 'FUN_0040fc20', 'FUN_0040efc0', 'FUN_0040f0d0'}
for _f in list(CHAPTER_INIT.values()) + GLOBAL_TABLE_INITS:
    for _c in re.findall(chr(92) + 'bFUN_[0-9a-f]{8}' + chr(92) + 'b', FULLBODY.get(_f, '')):
        _cb = FULLBODY.get(_c, '')
        if _cb and len(_cb.splitlines()) < 4000 and 'FUN_00405730' != _c and _c not in ('FUN_0040eac0', 'FUN_0040ffe0', 'FUN_004aa2c0'): CHAPFUNCS.add(_c)
_gt = {}
for _f in GLOBAL_TABLE_INITS:
    for _m in re.finditer(r'_?DAT_(009d3[d-f][0-9a-f]{2}) = &?(?:LAB|FUN)_([0-9a-f]{8});', FULLBODY.get(_f, '')):
        CHAPFUNCS.add('FUN_' + _m.group(2))
for _f in CHAPFUNCS:
    if _f not in body and _f in FULLBODY: body[_f] = FULLBODY[_f]
# scene-entry scripts: the room function of an interactive scene starts with a block (between DAT_008fe526 = 0xff and FUN_00416010)
# that plays what happens when you arrive (the killer bursting into Gina's room...). Each block becomes a synthetic function FUN_feXXXXXX.
ENTER_BLOCKS = {}
for _f in sorted({f for _, f in _rooms}):
    _m = re.search(r"DAT_008fe526 = 0xff;" + chr(10) + r"(.*?)" + chr(10) + r"\s*FUN_00416010\(\);", FULLBODY.get(_f, ''), re.S)
    if _m and _m.group(1).strip():
        _bl = _m.group(1); _d = _bl.count('{') - _bl.count('}')
        if re.search(chr(92) + 'b(uVar|iVar|cVar|bVar|sVar|pcVar|puVar|piVar|local_|param_|uStack|auStack)|goto ', _bl): continue          # uses locals of the room function
        if _d > 0: _bl += chr(10) + '}' * _d
        elif _d < 0: continue
        ENTER_BLOCKS[_f] = _bl
ENTER_CALLEES = set()
for _blk in ENTER_BLOCKS.values():
    for _c in re.findall(chr(92) + 'bFUN_[0-9a-f]{8}' + chr(92) + 'b', _blk):
        if _c in FULLBODY and len(FULLBODY[_c].splitlines()) < 4000: ENTER_CALLEES.add(_c)
for _f in ENTER_CALLEES:
    if _f not in body: body[_f] = FULLBODY[_f]
CHAPFUNCS |= ENTER_CALLEES
# small "wait until the spoken line is done" helpers (FUN_0043a140 tick + pump in a loop): real code, our pump ends the speech
for _f, _b in FULLBODY.items():
    if ('FUN_0043a140' in _b or 'DAT_005ffbe0' in _b) and 'FUN_004073f0' in _b and len(_b.splitlines()) < 60 and _f not in ('FUN_0043a140', 'FUN_004073f0'):
        CHAPFUNCS.add(_f); body.setdefault(_f, _b)
# per-frame callbacks of the cutscene players (FUN_0043a840(handle, &LAB_xxx, ...)): compiled so the player can call them every frame
for _f in set(CUTSCENES) | {f for _, f in _rooms}:
    for _l in re.findall(r'(?:&|chr)?LAB_([0-9a-f]{8})', FULLBODY.get(_f, '')):
        if 'FUN_' + _l in FULLBODY: CHAPFUNCS.add('FUN_' + _l); body.setdefault('FUN_' + _l, FULLBODY['FUN_' + _l])
CHAPFUNCS = {f for f in CHAPFUNCS if f not in defined and f not in SPECIAL and f in body and re.search('^(?:void|int|undefined[0-9]?|uint|char|byte|bool|short|ushort) ' + f + chr(92) + '(', body[f], re.M)}
funcs = sorted(set(chosen.values()) | ({'FUN_0040ca90'} - excl) | (inits - excl) | (CUTSCENES - excl) | {f for _, f in ROOMFN} | {'FUN_0043e5b0'} | CHAPFUNCS)      # + the game's 10 ms timer callback (frame tick flags)
funcs = [f for f in funcs if f not in excl]
calls = set()
for h in funcs: calls |= set(re.findall(r'\bFUN_[0-9a-f]{8}\b', body[h]))
stubs = sorted(calls - set(funcs) - defined - SPECIAL)
STATEFNS = set(re.findall(r'(?m)^int (FUN_[0-9a-f]{8})\(char param_1\)', SCENES))
STATEFNS |= set(open(ROOT + '/seed/state_functions.txt').read().split())      # scene state functions that are called without their argument
def _nparams(fn):
    m = re.search(r'^[A-Za-z_0-9 *]+? ' + fn + r'\(([^)]*)\)', body.get(fn, ''), re.M)
    if not m or m.group(1).strip() in ('', 'void'): return 0
    return m.group(1).count(',') + 1
def _pad(m):
    n = _nparams(m.group(1))
    if m.group(1) in STATEFNS: return m.group(1) + '(0xff);'      # scene state function called without its slot argument: refresh everything
    return m.group(1) + '(' + ','.join(['0'] * n) + ');' if n and m.group(1) in set(funcs) else m.group(0)
def conv(h):
    t = patch(body[h].strip('\n'))
    t = re.sub(r'\b(FUN_[0-9a-f]{8})\(\);', _pad, t)
    return re.sub(r'^(?:void|ushort|uint|byte|bool|undefined[0-9]?) (FUN_[0-9a-f]{8})\(', r'int \1(', t, count=1, flags=re.M)
out = ['/* generated by gen_handlers.py */']
known = set(re.findall(r'#define (\w+)', gl)) | set(re.findall(r'#define (\w+)', open('extra.h', encoding='latin1').read()))
alltext = chr(10).join(body[h] for h in funcs)
BS = chr(92)
missing = sorted(set(re.findall(BS + 'b_?DAT_[0-9a-f]{8}' + BS + 'b', alltext)) - known)
for nme in missing:
    byte = re.search(re.escape(nme) + r" (?:==|!=|=) '", alltext) is not None
    out.append('#define %s (*(%s*)0x%s)' % (nme, 'undefined1' if byte else 'undefined4', nme[-8:]))
out += ['int %s(){return 0;}' % t for t in sorted(set(re.findall('thunk_FUN_[0-9a-f]{8}', alltext)))]     # Ghidra thunk names
# Wait loops (`do { ... } while (cond || flag != 0)`) rely on drawing functions that consume a "frame pending" flag. We do not
# draw here, so a stubbed function that clears such a flag in the original simply clears it.
ZERO = "(?:'" + re.escape(chr(92)) + "0'|0)"
loopflags = set(re.findall(r'while \([^;{}]*?(_?DAT_[0-9a-f]{8}) != ' + ZERO + r'\)', alltext))
def _clears(st):
    t = body.get(st, '') or FULLBODY.get(st, '')
    return sorted({f for f in loopflags if re.search(re.escape(f) + ' = ' + ZERO + ';', t)})
_alltext_loops = alltext
setflags = set(re.findall(r'while \([^;{}]*?(_?DAT_[0-9a-f]{8}) == ' + ZERO + r'\)', _alltext_loops))
def _sets(st):
    t = body.get(st, '') or FULLBODY.get(st, '')
    return sorted({f for f in setflags if re.search(re.escape(f) + r" = (?:'" + re.escape(chr(92)) + r"x0[1-9]'|[1-9]);", t)})
stub_defs = []
for st in stubs:
    _tb = body.get(st, '') or FULLBODY.get(st, '')
    if re.search(r"while \(DAT_006d62d0 != " + ZERO + r"\)", _tb) and len(_tb) < 900:      # 'wait until the hero has finished speaking': our sequencer owns that (DAT_005ffbe0 stays set while a line is spoken)
        stub_defs.append('int %s(){ int g = 0; while (DAT_005ffbe0 != 0 && g++ < 60000) FUN_004073f0(); return 0; }' % st); continue
    fl = _clears(st)
    stub_defs.append('int %s(){%s%sreturn 0;}' % (st, ''.join('%s = 0; ' % f for f in fl), ''.join('%s = 1; ' % f for f in _sets(st))))
n_clearing = sum(1 for d in stub_defs if ' = 0;' in d or ' = 1;' in d)
out += stub_defs
print('stubs that clear a wait flag:', n_clearing)
out += ['int %s(){return 0;}' % s for s in sorted(inits & excl)]      # init functions that do not compile: no-op
for h in funcs:
    m = re.search(r'^(?:void|int) (FUN_[0-9a-f]{8})\(([^)]*)\)', body[h], re.M)
    if m: out.append('int %s(%s);' % (m.group(1), m.group(2)))
for h in funcs: out.append(conv(h))
out.append('static const struct { const char* tag; int code; int (*fn)(void); } g_handlers[]={')
out += ['  {"%s",%d,%s},' % (t, c, h) for (t, c), h in sorted(chosen.items())]
out.append('  {0,0,0}')
out.append('};')

# room offsets of the dialogue tables, scene chapter, item names per chapter
out.append('static const struct { const char* tag; long room_off; int chapter; } g_rooms[]={')
for tag, v in sorted(events.items()):
    rms = v.get('rooms_of_scene') or []
    ch = 1
    if rms:
        k = rms[0] // 1000
        ch = 1 if k <= 3 else min(6, k - 2)
    out.append('  {"%s",%dL,%d},' % (tag, v.get('room_off', 0), ch))
out.append('  {0,0,0}')
out.append('};')
rt = json.load(open('room_tag.json'))
_scene_tags = set(events)
for _r, _f in sorted(_rooms):
    if str(_r) in rt: continue
    for _c in re.findall(chr(92) + 'bFUN_[0-9a-f]{8}' + chr(92) + 'b', FULLBODY.get(_f, '')):
        _t = re.findall(r's_RESOURCE_([A-Z]\d\d)_', FULLBODY.get(_c, ''))
        if _t and _t[0] in _scene_tags: rt[str(_r)] = _t[0]; break
out.append('static const struct { int room; const char* tag; } g_roomtag[]={')
out += ['  {%s,"%s"},' % (r, t) for r, t in sorted(rt.items(), key=lambda kv: int(kv[0]))]
out.append('  {0,0}')
out.append('};')
items = json.loads(_opt(DATA + '/item_names_raw.json', '{}'))
order = ['00582540', '00583b90', '005859b0', '005882c0', '0058bc20', '0058ced0']
out.append('static const char* g_items[6][64]={')
for a in order:
    row = ['0'] * 64
    for k, vname in items.get(a, {}).items():
        if int(k) < 64: row[int(k)] = '"%s"' % vname.replace('"', "'")
    out.append('  {' + ','.join(row) + '},')
out.append('};')
out.append('static const struct { int room; int (*fn)(void); } g_roomfn[] = {' + ','.join('{%d,%s}' % (r, f) for r, f in ROOMFN if f in set(funcs)) + ',{0,0}};')
out.append('static int (*const g_chapter_init[7])(void) = {0,' + ','.join(CHAPTER_INIT[k] if CHAPTER_INIT[k] in set(funcs) else '0' for k in range(1, 7)) + '};')
out.append('static int (*const g_chapter_start[7])(void) = {0,' + ','.join(CHAPTER_START[k] if CHAPTER_START[k] in set(funcs) else '0' for k in range(1, 7)) + '};')
out.append('static const struct { unsigned addr; int (*fn)(void); } g_labfn[] = {' + ','.join('{0x%s,%s}' % (f[4:], f) for f in sorted(set(funcs)) if re.search('^(?:void|int) ' + f + chr(92) + '(void' + chr(92) + ')', body[f], re.M) or f in CHAPFUNCS) + ',{0,0}};')
_enter_defs = []
_have = set(funcs)
for _f, _blk in ENTER_BLOCKS.items():
    _name = 'FUN_fe' + _f[6:]
    _enter_defs.append('int ' + _name + '(void)' + chr(10) + '{' + chr(10) + patch(_blk) + chr(10) + '  return 0;' + chr(10) + '}')
out += _enter_defs
out.append('static const struct { int room; int (*fn)(void); } g_enter[] = {' + ','.join('{%d,FUN_fe%s}' % (r, f[6:]) for r, f in sorted(_rooms) if f in ENTER_BLOCKS) + ',{0,0}};')
_txt = chr(10).join(out)
_th = sorted(set(re.findall('thunk_FUN_[0-9a-f]{8}', _txt)) - set(re.findall(r'(?m)^int (thunk_FUN_[0-9a-f]{8})\(', _txt)))
out[1:1] = ['int %s(){return 0;}' % t for t in _th]          # Ghidra thunk names used by functions compiled later (entry scripts, chapter code)
open('handlers_gen.inc', 'w', encoding='latin1').write(chr(10).join(out) + chr(10))
# save games: every game variable the compiled handlers / state code assign to (the story flags and counters), with its size
_sz = {'undefined': 1, 'undefined1': 1, 'char': 1, 'byte': 1, 'undefined2': 2, 'short': 2, 'ushort': 2, 'int': 4, 'uint': 4, 'undefined4': 4}
_typ = {m.group(1): m.group(2).strip() for m in re.finditer(r'#define (DAT_[0-9a-f]{8}) \(\*\((.+?)\*\)0x', gl)}
_alltext = chr(10).join(body[h] for h in funcs if h not in CHAPFUNCS) + chr(10) + SCENES
_vars = sorted({m.group(1).lstrip('_') for m in re.finditer(r'(?m)^\s*(_?DAT_[0-9a-f]{8}) (?:=|\+=|-=|\|=|&=) ', _alltext)})
_sv = [(int(v[4:], 16), _sz.get(_typ.get(v, ''), 1)) for v in _vars]
_sv += [(0x9dcd6a, 1), (0x809c40, 24), (0x7a7180, 96)]       # inventory (written by our own pick-up hook): count, slot->item, item->slot
open('savevars_gen.inc', 'w').write('static const struct { unsigned addr; unsigned char size; } g_savevars[] = {' + ','.join('{0x%x,%d}' % x for x in _sv) + '};' + chr(10))
print('save variables:', len(_sv))
print('handlers compiled in:', len(funcs), '| table entries', len(chosen), '| stubs', len(stubs), '| excluded', len(excl))
