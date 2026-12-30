"""Add the functions that failed in the last tools/experiments/full_recompile.py run to native/failing.txt"""
import os
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace(chr(92), '/')
new = set(open(ROOT + '/docs/FULL_RECOMPILE.txt').read().split('failing: ')[1].split())
p = ROOT + '/native/failing.txt'; old = set(open(p).read().split()) if os.path.exists(p) else set()
open(p, 'w').write(chr(10).join(sorted(old | new)) + chr(10)); print('failing: %d (+%d new)' % (len(old | new), len(new - old)))
