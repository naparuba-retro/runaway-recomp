"""Kills the game when nobody drives it any more (so it can never stay locked on the user's screen).
usage: watchdog.py PID [IDLE_SECONDS=150] [HARD_SECONDS=2400]
tools/play.py touches play.alive on every command; no touch for IDLE seconds, or HARD seconds in all, ends the game.
Also ends it at once when the file play.kill exists."""
import os, sys, time, subprocess
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))) + os.sep + 'build' + os.sep
pid = int(sys.argv[1]); idle = float(sys.argv[2]) if len(sys.argv) > 2 else 150; hard = float(sys.argv[3]) if len(sys.argv) > 3 else 2400
alive, kill = ROOT + 'play.alive', ROOT + 'play.kill'
start = time.time(); open(alive, 'w').close()
def running():
    out = subprocess.run(['tasklist', '/FI', 'PID eq %d' % pid], capture_output=True, text=True).stdout
    return str(pid) in out
while running():
    now = time.time()
    last = os.path.getmtime(alive) if os.path.exists(alive) else start
    if os.path.exists(kill) or now - last > idle or now - start > hard:
        subprocess.run(['taskkill', '/F', '/T', '/PID', str(pid)], capture_output=True)
        break
    time.sleep(2)
if os.path.exists(kill): os.remove(kill)
