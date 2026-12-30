import os as _os; _REPO = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))).replace(chr(92), '/')
# do.py CODE VERB [ITEM]: like a player: hover the hotspot, right-click until the wanted verb, left-click
import sys, time
args = [int(v) for v in sys.argv[1:]]; sys.argv = ['x']
exec(open((_REPO + '/tools/r2act.py')).read().split("if __name__")[0])
code, verb = args[0], args[1]
p = aim(code)
if not p: raise SystemExit('cannot reach %d %s' % (code, name(code)))
for i in range(4):
    if u8(0xfd8d48) == verb: break
    ctl('click', p[0], p[1], 'r'); time.sleep(1.5)
v = u8(0xfd8d48); ctl('click', p[0], p[1]); print('%s at %s verb %d' % (name(code), p, v))
