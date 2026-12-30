"""Detect, for every recorded click, whether the full-screen inventory menu was showing (the pink 'Runaway' logo at the top right of the
menu); writes build/replay_ui.json {t: bool}. Needs ffmpeg and Pillow."""
import gzip, json, os, subprocess, sys
from PIL import Image
import numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace(chr(92), '/')
rows = [json.loads(l) for l in gzip.open(ROOT + '/recordings/chapitre1/state.jsonl.gz', 'rt')]
prev = False; ts = []
for r in rows:
    if r['l'] and not prev and r['t'] > 580: ts.append(round(r['t'], 3))
    prev = r['l']
res = {}
for t in ts:
    p = ROOT + '/build/_ui.png'
    subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-ss', '%.3f' % max(0, t - 0.04), '-i', ROOT + '/recordings/chapitre1/screen_small.mp4', '-frames:v', '1', p])
    try: a = np.array(Image.open(p).convert('RGB')).astype(int)
    except Exception: continue
    reg = a[100:180, 780:1000]                    # logo area of the menu screens
    pink = ((reg[:, :, 0] > 120) & (reg[:, :, 2] > 80) & (reg[:, :, 1] < 90)).sum()
    res[str(t)] = bool(pink > 100)
json.dump(res, open(ROOT + '/build/replay_ui.json', 'w'))
print(sum(res.values()), 'of', len(res), 'clicks with the inventory menu open')
