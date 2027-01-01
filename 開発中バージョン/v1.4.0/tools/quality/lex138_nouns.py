"""単独名詞と、同じ読みの名詞＋助詞の出現数を学習用 reads.tsv で比較する。"""
from collections import Counter
from pathlib import Path
import argparse
import re

PARTICLES = frozenset('でにがやとはへもの')
KANA = re.compile('[ぁ-ゖー]{2,10}')
HAN = re.compile('[一-鿿々]')
NOUN = re.compile('[一-鿿々ぁ-ゖァ-ヺー]{0,8}[一-鿿々]')


def collect(src):
    # 文章の途中の「日も」「酢で」を単独入力の頻度として扱わないように、
    # 読みが完全に一致する隣接語と、文頭の用法を別々に数える。
    totals, full, nouns, initial = (Counter() for _ in range(4))
    split, initial_split = Counter(), Counter()
    with src.open(encoding='utf-8-sig') as lines:
        for line in lines:
            _, _, tags, tokens = line.split('\t')
            tagged = None
            prev = None
            for i, token in enumerate(tokens.split()):
                word, _, rd = token.rpartition('/')
                if rd in PARTICLES and word == rd and prev and HAN.search(prev[0]):
                    joined = prev[1] + rd
                    split[joined] += 1
                    if i == 1:
                        initial_split[joined] += 1
                prev = word, rd
                if not rd or rd[-1] not in PARTICLES or not KANA.fullmatch(rd):
                    continue
                totals[rd] += 1
                if not NOUN.fullmatch(word):
                    continue
                key = rd, word
                full[key] += 1
                if not i:
                    initial[key] += 1
                if tagged is None:
                    tagged = set(tags.split())
                if 'n' + word in tagged:
                    nouns[key] += 1
    for key, count in sorted(full.items()):
        rd, word = key
        total, nominal = totals[rd], nouns[key]
        head, other, other_head = initial[key], split[rd], initial_split[rd]
        # Ensure a clear preference over other one-word readings and over
        # two-word analyses, including when compared at sentence start.
        if count < 20 or count * 4 < total * 3 or nominal * 5 < count * 4:
            continue
        if not other or count * 3 < 4 * other or head < 4 or head < 3 * other_head:
            continue
        if count + 5 * head < 3 * (other + 5 * other_head):
            continue
        yield rd, word, count, total, nominal, head, other, other_head


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('reads', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    rows = list(collect(args.reads))
    if not rows:
        raise ValueError('名詞の集計対象がありません')
    with args.output.open('w', encoding='utf-8', newline='\n') as out:
        print('# reading\tword\thits\tall\tnominal\tinitial\tsplit\tinitial_split', file=out)
        for row in rows:
            print(*row, sep='\t', file=out)
    print(len(rows), 'noun readings')


if __name__ == '__main__':
    main()
