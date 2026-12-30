import os as _os; ROOT = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))).replace(chr(92), '/'); BUILD = ROOT + '/build'; DATA = ROOT + '/data'; GEN = ROOT + '/gen'; SRC = ROOT + '/src'; GAME = 'C:/Games/Runaway - A Road Adventure'
"""Build the scene graph and per-object event table from the decompiled handlers.
Outputs events.json (analysis) and events_gen.inc (C tables).
Pipeline: room id -> room function (main loop dispatch in FUN_00406450) -> loader -> RESOURCE tag;
scene init function (called right before the state function in the loader) installs handler[code] pointers."""
import json, re, os, collections
os.chdir(BUILD)
names = json.load(open('fnames.json'))
idx = {n: i for i, n in enumerate(names)}
src = {n: open('fn/f%04d.c' % i, encoding='latin1').read() for n, i in idx.items()}
labs = open(DATA + '/decomp_labs.c', encoding='latin1').read()
lp = re.split(r'\n// ==== (FUN_[0-9a-f]+) @ ([0-9a-f]+)\n', labs)
body = dict(src)
for i in range(1, len(lp), 3): body.setdefault(lp[i], lp[i + 2])

inc = open('scenes_gen.inc', encoding='latin1').read()
tag_loader = dict(re.findall(r'\{"(\w+)",(FUN_[0-9a-f]{8}),', inc))
loader_tag = {v: k for k, v in tag_loader.items()}

# 1. room id -> room function (dispatch in the main loop), then -> tag
main = src['FUN_00406450']
room_fn = {}
for m in re.finditer(r'if \(([^{};]*?)\) \{\s*(FUN_[0-9a-f]{8})\(\);', main):
    rooms = [int(x, 0) for x in re.findall(r'DAT_006f62f8 == (0x[0-9a-f]+|\d+)', m.group(1))]
    for r in rooms: room_fn.setdefault(r, m.group(2))
def callees(fn): return set(re.findall(r'\bFUN_[0-9a-f]{8}\b', body.get(fn, ''))) - {fn}
def tag_of(fn):
    seen = {fn}; frontier = [fn]
    for _ in range(3):
        nxt = []
        for f in frontier:
            for c in callees(f):
                if c in loader_tag: return loader_tag[c]
                if c not in seen and int(c[4:], 16) < 0x58f000: seen.add(c); nxt.append(c)
        frontier = nxt
    return None
room_tag = {}
for r, fn in room_fn.items():
    t = tag_of(fn)
    if t: room_tag[r] = t
print('room ids dispatched', len(room_fn), 'mapped to a scene tag', len(room_tag))
json.dump({str(k): v for k, v in room_tag.items()}, open('room_tag.json', 'w'))

# 2. per scene: init function and handler table
import struct
_d003 = open('C:/Games/Runaway - A Road Adventure/Resource/RESOURCE.003', 'rb').read()
tab003 = struct.unpack_from('<1021I', _d003, 0x141)
def lit(s): return int(s, 0)
events = {}
for tag, ln in tag_loader.items():
    t = src[ln]
    m = re.search(r'(FUN_[0-9a-f]{8})\(\);\s*\n\s*(FUN_[0-9a-f]{8})\(0xff\);', t)
    if not m: continue
    init = body.get(m.group(1), ''); sfn = m.group(2)
    handlers = {}
    for h in re.finditer(r'(_?DAT_009d4[0-9a-f]{3}) = (?:&LAB_|FUN_)([0-9a-f]{8});', init):
        a = int(h.group(1).split('_')[-1], 16)
        if 0x9d4294 <= a < 0x9d4294 + 99 * 4 and (a - 0x9d4294) % 4 == 0:
            handlers[(a - 0x9d4294) // 4] = 'FUN_' + h.group(2)
    ev = {}
    for code, hf in handlers.items():
        b = body.get(hf, '')
        if hf == 'FUN_004aa2c0' or len(b.splitlines()) < 3: continue
        rooms = sorted({int(x, 0) for x in re.findall(r'DAT_006f62f8 = (0x[0-9a-f]+|\d+);', b)})
        flags = re.findall(r'\b(DAT_009d4[0-9a-f]{3}) = (0x[0-9a-f]+|\d+|\'[^\']*\');', b)
        flags = [(int(a.split('_')[-1], 16), (lit(v) if not v.startswith("'") else (int(v[3:5], 16) if v.startswith("'\\x") else (0 if v == "'\\0'" else ord(v[1]))))) for a, v in flags]
        loops = bool(re.search(r'\b(do|while|for)\b', b))
        targets = sorted({room_tag[r] for r in rooms if r in room_tag})
        sp = re.search(r'FUN_004139b0\(1,(0x[0-9a-f]+|\d+),(0x[0-9a-f]+|\d+|\w+)\)', b)
        g = int(sp.group(1), 0) if sp else -1
        v = (int(sp.group(2), 0) if re.fullmatch(r'0x[0-9a-f]+|\d+', sp.group(2)) else 0) if sp else 0
        ev[code] = {'handler': hf, 'rooms': rooms, 'targets': targets, 'flags': flags, 'loops': loops, 'g': g, 'v': v,
                    'lines': len(b.splitlines()), 'state_calls': len(re.findall(re.escape(sfn) + r'\(', b))}
    # dialogue table of the scene: RESOURCE.003 record picked by the room id the loader uses
    kk = re.search(r'\(&DAT_0080a480\)\[\(?(?:int\))?\(?DAT_006f62f8(?: - (\d+))?\)? / 10\]', t)
    K = int(kk.group(1)) if kk and kk.group(1) else 0
    rms = sorted(r for r, tg in room_tag.items() if tg == tag)
    off = 0
    if rms:
        i = (rms[0] - K) // 10
        if 0 <= i < 1021 and tab003[i]: off = tab003[i]
    events[tag] = {'init': m.group(1), 'state_fn': sfn, 'events': ev, 'room_off': off, 'rooms_of_scene': rms}
json.dump(events, open('events.json', 'w'), indent=1)
tot = sum(len(v['events']) for v in events.values())
ex = sum(1 for v in events.values() for e in v['events'].values() if e['targets'])
fl = sum(1 for v in events.values() for e in v['events'].values() if e['flags'] and not e['targets'])
print('scenes with handler tables', len(events), '| handlers', tot, '| exits with a known target scene', ex, '| flag handlers', fl)
edges = collections.Counter()
for tag, v in events.items():
    for e in v['events'].values():
        for t in e['targets']: edges[(tag, t)] += 1
print('distinct scene links', len(edges))

# 3. C table
rows = []
for tag, v in sorted(events.items()):
    for code, e in sorted(v['events'].items(), key=lambda kv: int(kv[0])):
        speaks = e['g'] >= 0 and v['room_off'] and not e['loops']
        if not e['targets'] and not e['flags'] and not speaks: continue
        if e['loops'] and not e['targets']: continue          # blocking script we cannot run: skip
        tg = e['targets'][:2]
        fl = [(a, b) for a, b in e['flags'] if 0 <= b < 32][:3]
        rows.append('  {"%s",%d,%d,{%s},%d,{%s},{%s},%d,%d,%dL},' % (tag, code, len(tg), ','.join('"%s"' % t for t in tg) or '0',
                    len(fl), ','.join('0x%x' % a for a, _ in fl) or '0', ','.join(str(b) for _, b in fl) or '0',
                    e['g'] if speaks else -1, e['v'], v['room_off']))
out = ['/* generated by gen_events.py: what activating an object does (exit target scene, story-state flags set, spoken line) */',
       'static const struct { const char* tag; int code; int nt; const char* targets[2]; int nf; unsigned faddr[3]; int fval[3]; int g, v; long room_off; } g_events[]={']
out += rows + ['  {0,0,0,{0,0},0,{0,0,0},{0,0,0},-1,0,0L}', '};']
open('events_gen.inc', 'w', encoding='latin1').write(chr(10).join(out) + chr(10))
print('event rows', len(rows), 'with a spoken line', sum(1 for r in rows if ',-1,' not in r[-30:]))

# 4. item-by-object use table: the scene's first init function (called right after FUN_00436850 in the loader)
#    fills DAT_00900860[(item * 31 + code) * 4] (short action, short position mode). Action 1 or 5 = "generic use",
#    which runs the object's normal handler; other numbers are special reactions we do not run yet.
use_rows = []
for tag, ln in sorted(tag_loader.items()):
    t = src[ln]
    cands = [c for c in re.findall(r'\bFUN_[0-9a-f]{8}\b', t) if c in body and len(re.findall('DAT_0090', body[c])) > 20]
    if not cands: continue
    b = body[cands[0]]
    for m in re.finditer(r'\b_?DAT_(009008[0-9a-f]{2}|00900[9a-f][0-9a-f]{2}|0090[1-9a-f][0-9a-f]{3}) = (0x[0-9a-f]+|\d+);', b):
        a = int(m.group(1), 16) - 0x900860
        if a < 0 or a % 4: continue
        idx = a // 4
        item, code = idx // 31, idx % 31
        if int(m.group(2), 0) not in (0, 1, 5): use_rows.append((tag, item, code))
with open('events_gen.inc', 'a', encoding='latin1') as f:
    f.write('static const struct { const char* tag; int item; int code; } g_use[]={' + chr(10))
    for r in use_rows: f.write('  {"%s",%d,%d},' % r + chr(10))
    f.write('  {0,0,0}' + chr(10) + '};' + chr(10))
print('use rows (special combinations):', len(use_rows), 'scenes', len({r[0] for r in use_rows}))

# 5. verb table and item table with real action numbers. The click path stores the action number in DAT_007fec20 and
#    calls (&DAT_009d3de0)[action](); entries from 301 up are the per-scene handler table, so handler index = action - 301.
verb_rows, useact_rows = [], []
for tag, ln in sorted(tag_loader.items()):
    t = src[ln]
    cands = [c for c in re.findall(r'\bFUN_[0-9a-f]{8}\b', t) if c in body and len(re.findall('DAT_00a2b2', body[c])) > 5]
    if not cands: continue
    b = body[cands[0]]
    for m in re.finditer(r'\b(_?)DAT_(00a2b[0-9a-f]{3}) = (0x[0-9a-f]+|\d+);', b):
        a = int(m.group(2), 16) - 0xa2b2a0
        if not 0 <= a < 4 * 6 * 40: continue
        v = int(m.group(3), 0)
        if a % 4 == 0: act = (v & 0xffff) if (m.group(1) == '_' and v > 0xffff) else v
        else: continue
        code, verb = (a // 4) // 6, (a // 4) % 6
        if act >= 301: verb_rows.append((tag, code, verb, act))
    for m in re.finditer(r'\b_?DAT_(0090[0-9a-f]{4}) = (0x[0-9a-f]+|\d+);', body[cands[0]] if False else b):
        pass
for tag, ln in sorted(tag_loader.items()):
    t = src[ln]
    cands = [c for c in re.findall(r'\bFUN_[0-9a-f]{8}\b', t) if c in body and len(re.findall('DAT_0090', body[c])) > 20]
    if not cands: continue
    for m in re.finditer(r'\b(_?)DAT_(0090[0-9a-f]{4}) = (0x[0-9a-f]+|\d+);', body[cands[0]]):
        a = int(m.group(2), 16) - 0x900860
        if a < 0 or a % 4: continue
        v = int(m.group(3), 0)
        act = (v & 0xffff) if (m.group(1) == '_' and v > 0xffff) else v
        idx = a // 4
        if act >= 301: useact_rows.append((tag, idx // 31, idx % 31, act))
with open('events_gen.inc', 'a', encoding='latin1') as f:
    f.write('static const struct { const char* tag; int code; int verb; int action; } g_verbs[]={' + chr(10))
    for r in verb_rows: f.write('  {"%s",%d,%d,%d},' % r + chr(10))
    f.write('  {0,0,0,0}' + chr(10) + '};' + chr(10))
    f.write('static const struct { const char* tag; int item; int code; int action; } g_useact[]={' + chr(10))
    for r in useact_rows: f.write('  {"%s",%d,%d,%d},' % r + chr(10))
    f.write('  {0,0,0,0}' + chr(10) + '};' + chr(10))
print('verb rows (action >= 301):', len(verb_rows), 'in', len({r[0] for r in verb_rows}), 'scenes | item rows with a real action:', len(useact_rows))

# 6. music per scene: the first literal track started (FUN_00409070(0, mode, channel, track, volume, loop, ...)) in the
#    scene's room function and what it calls (depth 3). Track n of the chapter's music file spans [t[n], t[n+1]).
music_rows = []
for tag in sorted(tag_loader):
    fns = {fn for r, fn in room_fn.items() if room_tag.get(r) == tag}
    seen = set(); frontier = list(fns); found = None
    for depth in range(4):
        nxt = []
        for f in frontier:
            if f in seen or f not in body: continue
            seen.add(f)
            m = re.search(r'FUN_00409070\(0,(?:0x)?[0-9a-f]+,(?:0x)?[0-9a-f]+,(0x[0-9a-f]+|\d+),', body[f])
            if m and not found: found = int(m.group(1), 0)
            nxt += [c for c in re.findall(r'\bFUN_[0-9a-f]{8}\b', body[f]) if int(c[4:], 16) < 0x58f000]
        if found: break
        frontier = nxt
    if found: music_rows.append((tag, found))
with open('events_gen.inc', 'a', encoding='latin1') as f:
    f.write('static const struct { const char* tag; int track; } g_music[]={' + chr(10))
    for r in music_rows: f.write('  {"%s",%d},' % r + chr(10))
    f.write('  {0,0}' + chr(10) + '};' + chr(10))
print('scenes with a music track:', len(music_rows), music_rows[:8])
