"""strglobals.py BUILD/globals.h: a global named s_<text>_<addr> is a string Ghidra found in the data: make it a char pointer whatever type another use gave it."""
import re, sys
p = sys.argv[1]; t = open(p, encoding='latin1').read().split('\n'); n = 0
for i, l in enumerate(t):
    m = re.match(r'#define (s_\w+?_([0-9a-f]{8})) (?:\(\*\((?:undefined\d?|char|byte|uchar|int|uint|undefined4)\*\)0x[0-9a-f]+\)|\(\(char\*\)0x[0-9a-f]+\))$', l)
    if m: t[i] = '#define %s (*(char(*)[4096])0x%s)' % (m.group(1), m.group(2)); n += 1
open(p, 'w', encoding='latin1', newline='').write('\n'.join(t)); print('string globals made char pointers:', n)
