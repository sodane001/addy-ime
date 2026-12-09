import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import score
d = os.path.dirname(os.path.abspath(__file__))
def load(t):
    r = {}
    for l in open(os.path.join(d, f'out_{t}.tsv'), encoding='utf-8'):
        c = l.rstrip('\n').split('\t')
        r[c[0]] = (score.norm(c[3]) in [score.norm(e) for e in c[2].split(' || ')], c)
    return r
a, b = load(sys.argv[1]), load(sys.argv[2])
out = []
for k in a:
    if a[k][0] != b[k][0]:
        c = b[k][1]
        out.append(('FIX ' if b[k][0] else 'REG ') + c[2] + ' => ' + c[3] + '   [' + c[5] + ']   ' + c[6])
out.sort()
open(os.path.join(d, f'diff_{sys.argv[2]}.txt'), 'w', encoding='utf-8').write('\n'.join(out))
print('fix', sum(1 for o in out if o.startswith('FIX')), 'reg', sum(1 for o in out if o.startswith('REG')))
