"""Run the port against the recorded timeline, in real time, from the new game to the end of the window asked for.
Usage: python -I tools/regress/run.py [seconds]   (default: up to the start of chapter 2, 1495 - 22.1 s)
Writes build/run_state.jsonl (state log, same fields as the recording), build/run.mp4 (the screen at 5 fps)."""
import os, subprocess, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace(chr(92), '/')
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_timeline
def main():
    secs = float(sys.argv[1]) if len(sys.argv) > 1 else 1495 - make_timeline.T0
    make_timeline.main()
    b = ROOT + '/build'
    cmd = [b + '/runaway_sdl.exe', '--newgame', '--timeline', b + '/timeline.txt', '--statelog', b + '/run_state.jsonl', '--capture', b + '/run.mp4', '--until', str(int(secs * 1000))]
    print(' '.join(cmd)); subprocess.run(cmd, cwd=b)
if __name__ == '__main__': main()
