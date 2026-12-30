"""Turn the recorded pointer of recordings/chapitre1/state.jsonl.gz into a timeline for `runaway_sdl.exe --timeline`.
One line per change: `ms x y left right`, ms counted from T0 (the start of the game proper: room 2010, the narration)."""
import gzip, json, os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace(chr(92), '/')
T0 = 22.1
PAUSES = [(408400, 7700)]      # ms from T0, duration ms: the recorded window was minimised (alt-tab): the original game stops its clock while it has no focus
def main(out=ROOT + '/build/timeline.txt'):
    rows = [json.loads(l) for l in gzip.open(ROOT + '/recordings/chapitre1/state.jsonl.gz', 'rt')]
    last = None; n = 0
    with open(out, 'w') as f:
        for r in rows:
            if r['t'] < T0 or 'mx' not in r: continue
            cur = (r['mx'], r['my'], 1 if r['l'] else 0, 1 if r['r'] else 0)
            if cur != last:
                f.write('%d %d %d %d %d\n' % (round((r['t'] - T0) * 1000), cur[0], cur[1], cur[2], cur[3])); last = cur; n += 1
    with open(out + '.pauses', 'w') as pf:
        for a, d in PAUSES: pf.write('%d %d' % (a, d) + chr(10))
    print(n, 'pointer events ->', out)
if __name__ == '__main__': main(*sys.argv[1:2])
