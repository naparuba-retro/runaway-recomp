"""Summary of a NATIVE_DIFF run log: python -I tools/experiments/diff_summary.py LOG
Per function: number of tests, number of DIFFs, first differing addresses."""
import re, sys, collections
log = open(sys.argv[1], encoding='latin1', errors='replace').read().split('\n')
same = collections.Counter(); diff = collections.Counter(); first = {}; cur = []
for l in log:
    if l.startswith('   DIFF'): cur.append(l.strip())
    m = re.match(r'(same|DIFF) FUN_([0-9a-f]{8})', l)
    if m:
        f = 'FUN_' + m.group(2)
        if m.group(1) == 'same': same[f] += 1
        else: diff[f] += 1; first.setdefault(f, cur[:4])
        cur = []
print('functions tested:', len(set(same) | set(diff)), '| all same:', len(set(same) - set(diff)), '| with DIFF:', len(diff))
for f, n in diff.most_common(): print(f, 'DIFF x%d same x%d' % (n, same[f])); [print('    ' + x) for x in first[f]]
