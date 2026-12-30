"""Find the phase of the game's free-running timer counters (FUN_0040ca90, periods 2..200 ticks, 6 and 7) that makes the port's narration
timing match the original's: run the intro with the virtual clock (--fast, seconds per run) for every phase and compare the start of
every spoken line with the moment its subtitle appears in the recording.
Usage: python -I tools/regress/fit_phase.py [first last [step]]     (phases in ticks of 10 ms; default 0..199)"""
import json, os, subprocess, sys, numpy as np
from concurrent.futures import ThreadPoolExecutor
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); B = ROOT + '/build'
SRC = ROOT + '/recordings/chapitre1/screen.mp4'; T0 = 22.1; SECS = 125

def original_onsets():
    cache = B + '/orig_onsets.json'
    if os.path.exists(cache): return json.load(open(cache))
    raw = subprocess.run(['ffmpeg', '-loglevel', 'error', '-ss', str(T0), '-i', SRC, '-vf', 'fps=25,crop=1024:60:0:690,format=gray', '-t', str(SECS), '-f', 'rawvideo', '-'], capture_output=True).stdout
    v = np.frombuffer(raw[:len(raw) // (1024 * 60) * 1024 * 60], dtype=np.uint8).reshape(-1, 60, 1024)
    on = (v > 150).sum(axis=(1, 2)) > 40; out = []; s = None
    for i, x in enumerate(list(on) + [False]):
        if x and s is None: s = i
        if not x and s is not None:
            if i - s >= 3: out.append(s / 25.0)
            s = None
    json.dump(out, open(cache, 'w')); return out

def run(ph, extra=()):
    log = '%s/fit_%d.jsonl' % (B, ph)
    subprocess.run([B + '/runaway_sdl.exe', '--newgame', '--timeline', B + '/timeline.txt', '--statelog', log, '--fast', '--until', str(SECS * 1000), '--phase', str(ph)] + list(extra), cwd=B, capture_output=True)
    ev = [json.loads(l) for l in open(log) if '"ev":"voice"' in l]; os.remove(log)
    return [e['t'] / 1000.0 for e in ev]

def score(ev, orig):
    n = min(len(ev), len(orig))
    if n < 12: return 1e9, 0, None
    d = np.array(orig[:n]) - np.array(ev[:n]); d = d[3:]        # the first lines depend on the first click
    c = float(np.median(d)); r = d - c
    return float(np.abs(r).mean()), c, r

if __name__ == '__main__':
    a = [int(x) for x in sys.argv[1:]]; first, last, step = (a + [0, 199, 1][len(a):])[:3] if a else (0, 199, 1)
    orig = original_onsets(); res = []
    with ThreadPoolExecutor(4) as ex:
        for ph, ev in zip(range(first, last + 1, step), ex.map(run, range(first, last + 1, step))):
            s, c, r = score(ev, orig); res.append((s, ph, c)); print('phase %4d  mean error %.3f s  offset %.2f' % (ph, s, c), flush=True)
    res.sort(); print('best:', res[:8])
