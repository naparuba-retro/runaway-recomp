"""Compare build/replay_out.txt (runaway_sdl output of the replay) with build/replay_expect.txt: print the two inventory sequences."""
import os
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace(chr(92), '/')
out = open(ROOT + '/build/replay_out.txt').read().split('\n'); exp = open(ROOT + '/build/replay_expect.txt').read().split('\n')
mine = [tuple(l.split(':')[1].split()) for l in out if l.startswith('inv ids')][1:]
orig = [tuple(e.split('original inv:')[1].split()) for e in exp if 'original inv:' in e]
def distinct(seq):
    d = []
    for s in seq:
        if not d or d[-1] != s: d.append(s)
    return d
dm, do = distinct(mine), distinct(orig)
for i in range(max(len(dm), len(do))):
    a = dm[i] if i < len(dm) else (); b = do[i] if i < len(do) else ()
    print(i, 'ok  ' if a == b else 'DIFF', 'mine', ' '.join(a), '| orig', ' '.join(b))
