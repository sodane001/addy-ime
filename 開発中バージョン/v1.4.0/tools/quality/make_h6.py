"""Rebuild comparable, keystroke-level inputs from the held-out h6 texts.
Use the original annotations for ambiguous words. Do not consult engine predictions.
"""
import argparse
from collections import Counter
from pathlib import Path
import re
import subprocess
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / 'dict/src'
sys.path[:0] = [str(SRC / 'usage_v132/tools'), str(ROOT / 'tools/sim')]
from kana2romaji import conv
from numread import fix

MARK = re.compile(r'\[([^\[\]|]+)\|([^\[\]|]+)(?:\|([^\[\]|]+))?\]')
KANA = re.compile('[ぁ-ゖー、？！]*')
# Common readings of dates and counters in these sentences. These are only
# corrections of inverse-dictionary pronunciation, never the conversion result.
FIX = [('九/きゅう 時/', '九/く 時/'), ('四/よん 時/', '四/よ 時/'), ('四/し 時/', '四/よ 時/'),
       ('七/なな 時/', '七/しち 時/'), ('二/に 人/にん', '二/ふた 人/り'), ('一/いち 人/にん', '一/ひと 人/り'),
       ('二人/ににん', '二人/ふたり'), ('一/いち 週間/', '一/いっ 週間/'), ('何/なん 日/ひ ', '何/なん 日/にち '),
       ('今/こん ', '今/いま '), ('明日/あす ', '明日/あした '), ('夜/よ ', '夜/よる '), ('後/のち ', '後/あと ')]


def annotated():
    rows = {}
    with zipfile.ZipFile(SRC / 'usage_v133/text/h6.zip') as z:
        for name in sorted(z.namelist()):
            for line in z.read(name).decode('utf-8-sig').splitlines():
                line = re.sub('[「」・]', '', line.strip())
                if line and not line.startswith('#'):
                    plain = MARK.sub(r'\1', line)
                    rows[plain] = line
    return rows


def reading(text, cut, marked):
    for a, b in FIX:
        cut = cut.replace(a, b)
    cut = re.sub(r'(入れ\S*)/はいれ', r'\1/いれ', cut)
    pieces = [part.rsplit('/', 1) for part in cut.split()]
    offsets = []
    start = 0
    for word, pron in pieces:
        offsets.append([start, start + len(word), pron])
        start += len(word)
    assert ''.join(a for a, b in pieces) == text
    target = ''
    for m in MARK.finditer(marked):
        word, pron = m.group(1, 2)
        if not target:
            target = word
        a = len(MARK.sub(r'\1', marked[:m.start()]))
        b = a + len(word)
        group = [i for i, (s, e, _) in enumerate(offsets) if s < b and a < e]
        first, last = group[0], group[-1]
        left, right = text[offsets[first][0]:a], text[b:offsets[last][1]]
        if KANA.fullmatch(left + right):
            for i in group:
                offsets[i][2] = ''
            offsets[first][2] = left + pron + right
        elif pron not in ''.join(offsets[i][2] for i in group):
            return None
    return fix(text, ''.join(p for _, _, p in offsets)), target


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('reader', type=Path, help='reader5.exe from usage_v132/tools')
    p.add_argument('out', type=Path)
    a = p.parse_args()
    a.out.mkdir(exist_ok=True, parents=True)
    raw, decoded = a.out / 'h6.txt', a.out / 'h6reads.tsv'
    with zipfile.ZipFile(SRC / 'usage_v133/text/usage_text_v133.zip') as z:
        raw.write_bytes(z.read('h6.txt'))
    subprocess.run([a.reader.resolve(), ROOT / 'dict', raw, decoded], check=True)
    annotated_texts = annotated()
    counts = Counter()
    with (a.out / 'h6dev.tsv').open('w', encoding='utf8', newline='\n') as dev, \
         (a.out / 'h6test.tsv').open('w', encoding='utf8', newline='\n') as test, \
         decoded.open(encoding='utf8') as rows:
        for i, row in enumerate(rows):
            text, kana, _, cut = row.rstrip('\n').split('\t')
            result = reading(text, cut, annotated_texts.get(text, '')) if kana else None
            if not result or not KANA.fullmatch(result[0]):
                counts['skipped'] += 1
                continue
            r, target = result
            # Fixed before tuning. Keep the much larger part for the final count.
            split = 'dev' if i % 5 == 0 else 'test'
            print(conv(r), r, text, target, sep='\t', file=dev if split == 'dev' else test)
            counts[split] += 1
            counts[split + '_marked'] += bool(target)
    print(dict(counts))


if __name__ == '__main__':
    main()
