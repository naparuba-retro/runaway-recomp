import os as _os; _REPO = _os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))).replace(chr(92), '/')
# Runaway 2 chapter cheat (game in play, menu closed, not in a cinematic): python -I tools/r2jump.py SCENE   (1000 ch1, 3000 ch2, 7000 ch3, 2000 ch4, 4000 ch5, 5000 ch6)
import sys, struct
s = int(sys.argv[1])
sys.argv = ['x']
exec(open((_REPO + '/tools/r2act.py')).read().split("if __name__")[0])
wr(0xfdb7b6, struct.pack('<H', s))
