"""Generated full-name stress tests, with and without an honorific.
Compare against dictionary spellings. These are fictional combinations.
"""
import argparse
from pathlib import Path
from collections import Counter, defaultdict
import random
import re
import subprocess

from names import ROOT, lexicon, listed, conv


def generate(out):
    given = listed()
    family = defaultdict(dict)
    possible = defaultdict(set)
    for r, w, cost, lid in lexicon():
        if not re.fullmatch('[ぁ-ゖー]+', r) or not re.fullmatch('[一-鿿々ぁ-ゖァ-ヶー]+', w):
            continue
        if lid == 1923 and 2 <= len(r) <= 6 and len(w) > 1 and cost < 5400:
            family[r][w] = min(family[r].get(w, 10000), cost)
        if lid in (1921, 1922, 1923) and cost <= 7600 and r in given:
            possible[r].add(w)
    common = sorted(family, key=lambda r: (min(family[r].values()), r))[:250]
    rng = random.Random(1334)
    with out.open('w', encoding='utf8', newline='\n') as fp:
        for g, prefs in given.items():
            for ending in ('さん', 'さんに', 'さま', 'さんがきた', '', 'さんとあう'):
                r = rng.choice(common)
                kana = r + g + ending
                surname = min(family[r], key=family[r].get)
                tails = {'さま':'様', 'さんがきた':'さんが来た', 'さんとあう':'さんと会う'}
                tail = tails.get(ending, ending)
                expected = surname + prefs[0] + tail
                print(conv(kana), kana, expected, ending or 'bare', r, g, ','.join(family[r]),
                      ','.join(sorted(set(prefs) | possible[g])), tail, sep='\t', file=fp)


def run(args):
    source = args.work / 'fullnames.tsv'
    if not source.exists():
        generate(source)
    def output(tag):
        return args.work / f'full_{tag}{args.ms}.tsv'
    subprocess.run([args.exe.resolve(), args.dict, source, output(args.tag), str(args.ms)], check=True)
    def read(file):
        return [l.split('\t') for l in file.read_text(encoding='utf8').splitlines()]
    rows = read(source)
    old = read(output(args.base or args.tag))
    new = read(output(args.tag))
    assert len(rows) == len(old) == len(new)
    stats = defaultdict(Counter)
    with output(args.tag).with_suffix('.diff').open('w', encoding='utf8') as fp:
        for r, a, b in zip(rows, old, new):
            assert r[1] == a[1] == b[1]
            valid = {s + g + r[8] for s in r[6].split(',') for g in r[7].split(',')}
            hit, was = b[3] in valid, a[3] in valid
            v = Counter(n=1, first=b[3] == r[2], name=hit, gain=hit and not was, lost=was and not hit)
            stats[r[3]].update(v)
            if r[3] != 'bare':
                stats['honorific'].update(v)
            if not hit:
                print(r[1], r[2], a[3], b[3], b[5], 'lost' if was else '', sep='\t', file=fp)
    for name, v in stats.items():
        print(name, dict(v))


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('exe', type=Path)
    p.add_argument('tag')
    p.add_argument('--ms', type=int, choices=[0,1], default=0)
    p.add_argument('--base')
    p.add_argument('--work', type=Path, default=ROOT / 'build/lab')
    p.add_argument('--dict', type=Path, default=ROOT / 'dict')
    run(p.parse_args())
