"""Check spoken letter names alone and with Japanese words around them.
These are coverage checks of the published word list, not held-out material."""
from collections import Counter, defaultdict
from pathlib import Path
import argparse
import os
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / 'dict/src/usage_v134'), str(ROOT / 'tools/sim')]
from initialisms import entries
from kana2romaji import conv


def main(a):
    a.work.mkdir(exist_ok=True, parents=True)
    cases = []
    for r,w in entries():
        for key, before, after in [('alone','',''),('particle','','の'),('sentence','きょうは','についてしらべた'),
                                   ('object','','をかくにんする')]:
            kana = before + r + after
            cases.append((conv(kana), kana, w, key, r))
    test = a.work / 'letters.tsv'
    test.write_text(''.join('\t'.join(t)+'\n' for t in cases), encoding='utf8', newline='\n')
    file = lambda tag: a.work / f'letters_{tag}_{a.ms}.tsv'
    env = dict(os.environ, ADDY_TUNE=a.tune)
    subprocess.run([a.exe, a.dict, test, file(a.tag), str(a.ms)], env=env, check=True)
    read = lambda tag: [s.split('\t') for s in file(tag).read_text(encoding='utf8').splitlines()]
    got, old = read(a.tag), read(a.base or a.tag)
    assert len(got) == len(old) == len(cases)
    stats = defaultdict(Counter)
    with file(a.tag).with_suffix('.diff').open('w', encoding='utf8',newline='\n') as f:
        for (_, r, expected, key, fragment), x, y in zip(cases, old, got):
            assert x[1] == y[1] == r, (r,x[1],y[1])
            good = lambda t: expected == t if key=='alone' else expected in t
            before, after = good(x[3]), good(y[3])
            for category in (key, 'all'):
                stats[category].update(n=1, old=before, now=after, plus=after and not before, minus=before and not after)
            if not after:
                print(key, fragment, expected, x[3], y[3], y[5], sep='\t',file=f)
    for key,c in stats.items():
        print(key,dict(c))


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('exe', type=Path)
    p.add_argument('tag')
    p.add_argument('--dict', type=Path, default=ROOT / 'dict')
    p.add_argument('--work', type=Path, default=ROOT / 'build/lab')
    p.add_argument('--base')
    p.add_argument('--ms',type=int,choices=[0,1],default=0)
    p.add_argument('--tune',default='')
    main(p.parse_args())
