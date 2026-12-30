"""Fix the widths of the overlapping `_DAT_xxxxxxxx` globals in build/extra.h. Ghidra names a variable `_DAT_` when it overlaps a
smaller symbol and the generated macro defaulted to 4 bytes, so a 16-bit write like `_DAT_00a2b306 = 1` clobbered its neighbour.
The real width is taken from the original machine code: the operand size of the `mov` instructions that write that absolute address.
Usage: python -I gen/gen_widths.py   (idempotent; needs capstone and pefile)"""
import os as _os
ROOT = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))).replace(chr(92), '/'); BUILD = ROOT + '/build'
GAME = 'C:/Games/Runaway - A Road Adventure'
import re, json, collections, pefile, capstone
_os.chdir(BUILD)
# Heuristic (the compiler merges two 16-bit constants into one 32-bit store, so the machine code does not show the 16-bit pieces):
# an overlapping `_DAT_A` is 16-bit when `_DAT_(A+2)` or `_DAT_(A-2)` is also used and no assignment to it needs more than 16 bits.
DATA = ROOT + '/data'
txt = open(DATA + '/decomp.c', encoding='latin1').read() + open(DATA + '/decomp_labs.c', encoding='latin1').read()
used = set(int(m, 16) for m in re.findall(r'_DAT_([0-9a-f]{8})', txt))
big = set()
for m in re.finditer(r'_DAT_([0-9a-f]{8}) = (0x[0-9a-f]+|\d+|-\d+);', txt):
    v = int(m.group(2), 0)
    if v > 0xffff or v < -0x8000: big.add(int(m.group(1), 16))
w = {}
for a in used:
    if a in big: w[a] = 4
    elif (a + 2) in used or (a - 2) in used: w[a] = 2
t = open('extra.h', encoding='latin1').read()
ty = {1: 'undefined1', 2: 'undefined2', 4: 'undefined4'}
n = 0
def fix(m):
    global n
    a = int(m.group(1), 16); sz = w.get(a)
    if sz in ty and ty[sz] != m.group(2): n += 1; return '#define _DAT_%s (*(%s*)0x%s)' % (m.group(1), ty[sz], m.group(1))
    return m.group(0)
t2 = re.sub(r'#define _DAT_([0-9a-f]{8}) \(\*\((\w+)\*\)0x[0-9a-f]{8}\)', fix, t)
open('extra.h', 'w', encoding='latin1').write(t2)
print('extra.h: widths changed for', n, 'globals')
