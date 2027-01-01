"""Exercise conversion with incomplete, repeated and noisy text.
Adapted from dict/src/usage_v133/tools/fuzz11.py. Use clausesim from this tree.
These are robustness checks. No assumptions about the correct spelling.
"""
import argparse
from pathlib import Path
import random
import subprocess
import time

ROOT = Path(__file__).resolve().parents[2]
P = '\x1f'
KANA = ''.join(map(chr, range(0x3041, 0x3097))) + 'ー'
ALL = KANA + '、。！？ABCabcXYZ0123456789０１２ＡＢ・「」（） 　-_/%&漢字変換アイウッー゛゜…〜ヴ々〆ゝゞ\u200b😀'
SAME = 'かみを はしを かいしゃの あめが こうざを かてい さきさんは さとう はるさんに じぇいあーるの ぴーてぃーえー さま くんは'.split()


def cases(n, seed):
    rng = random.Random(seed)
    lines = (ROOT / 'tools/sim/input18.tsv').read_text(encoding='utf-8-sig').splitlines()
    rows = [(r, w.split(' || ')[0]) for s in lines if s for _, r, w, *_ in [s.split('\t')]]
    def text(k):
        length = rng.choice([1, 2, 3, 5, 8, 13, 21, 34, 55, 89, 95, 96, 97, 125, 160])
        if k < 2:
            return ''.join(rng.choices(ALL if k else KANA, k=length))
        if k == 2:
            result = ''
            while len(result) < length:
                r = rng.choice(rows)[0]
                start = rng.randrange(len(r))
                result += r[start:start + rng.randint(1, 12)]
            return result
        if k == 3:
            r = rng.choice(rows)[0]
            return r[:rng.randint(1, len(r))]
        if k == 4:
            letters = list(rng.choice(rows)[0])
            for _ in range(3):
                letters[rng.randrange(len(letters))] = rng.choice(ALL)
            return ''.join(letters)
        if k == 5:
            return rng.choice(ALL) * length
        if k == 6:
            word = rng.choice(SAME)
            return word + rng.choice(rows)[0] + word + rng.choice(rows)[0]
        return ''.join(rng.choices(SAME, k=rng.randint(2, 9)))
    def before(k):
        if k == 0:
            return '', ''
        if k <= 3:
            parts = rng.choices(rows, k=rng.randint(1, 4))
            if k == 2:
                return (P.join(s[:rng.randint(1, len(s))] for _, s in parts),
                        P.join(r[:rng.randint(1, len(r))] for r, _ in parts))
            return P.join(s for _, s in parts), P.join(r for r, _ in parts[int(k == 3):])
        def random_parts():
            return P.join(text(rng.randrange(6)) for _ in range(rng.randint(1, 4)))
        a = random_parts()
        if k == 4:
            return a, random_parts()
        if k == 5:
            return a, a
        if k == 6:
            return P*rng.randint(1, 5), P*rng.randint(1, 5)
        if k == 7:
            return a + rng.choice(['。', '！', '？', P, '\u200b', 'です。', '']), a + rng.choice(['。', P, ''])
        return a, ''
    for i in range(n):
        s = text(i % 8)
        prev, reading = before(i // 8 % 9)
        yield '\t'.join([s, 'x', prev.split(P)[-1], prev, reading])


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--exe', type=Path, default=ROOT / 'tools/clause/clausesim.exe')
    p.add_argument('--dict', type=Path, default=ROOT / 'dict')
    p.add_argument('--work', type=Path, default=ROOT / 'build/lab')
    p.add_argument('--count', type=int, default=12000)
    p.add_argument('--seed', type=int, default=134)
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    src = a.work / f'fuzz_{a.seed}.tsv'
    src.write_text('\n'.join(cases(a.count, a.seed))+'\n', encoding='utf8', newline='\n')
    for mode in ['regular', 'cut']:
        dst = src.with_suffix('.' + mode)
        start = time.perf_counter()
        subprocess.run([a.exe, a.dict, src, dst, '0', *(['cut'] if mode == 'cut' else [])],
                       stdout=subprocess.PIPE, check=True, timeout=1800)
        lines = dst.read_text(encoding='utf8').split('\n')
        missing = sum(1 for x in lines[:-1] if not x.split('\t')[0])
        print(mode, 'rows', len(lines)-1, 'missing', missing, 'elapsed', round(time.perf_counter()-start, 2))
        assert len(lines) == a.count + 1 and not missing, 'lost a conversion'


if __name__ == '__main__':
    main()
