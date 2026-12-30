import json, sys
from PIL import Image, ImageChops
def load(r): return {d['mark']: d for d in map(json.loads, open('build/cmp/%s/marks.jsonl' % r))}
a, b = load('orig_ch2'), load('nat_ch2')
for m, x in a.items():
    y = b.get(m)
    if not y: print(m, 'missing in port'); continue
    diff = [k for k in ('room', 'hero', 'cam', 'held', 'inv') if x[k] != y[k]] + (['flags'] if x['flags'][0xa0:] != y['flags'][0xa0:] else [])
    d = ImageChops.difference(Image.open('build/cmp/orig_ch2/%s.png' % m).convert('RGB'), Image.open('build/cmp/nat_ch2/%s.png' % m).convert('RGB')).convert('L').point(lambda p: 255 if p > 24 else 0)
    print('%-14s state %-30s pixels %.2f%% %s' % (m, ','.join(diff) or 'same', 100 * sum(d.histogram()[255:]) / (d.width * d.height), d.getbbox() or ''))
