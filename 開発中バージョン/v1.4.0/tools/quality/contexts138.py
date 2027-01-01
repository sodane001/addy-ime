"""Aggregate the locked h6 conversion results by overlap with development data.

This analysis never prints individual test cases. It measures literal overlap
within the project sources specified below. It cannot detect related wording
or overlap with a public model's pretraining corpus.
"""
import argparse
import collections
import hashlib
import json
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from report import ROOT, get_rows, right, score, simulated
from extract138 import selected
from make_h6 import MARK, annotated

PLAIN_SHA256 = 'a2b563efec8d9b604954bd0d12ce0d4902cf864dda13407988accb6bafc3edcb'


def first_mark(text, tags):
    tag = MARK.search(tags.get(text, ''))
    if not tag:
        return
    word, reading = tag.group(1, 2)
    start = tag.start()  # No earlier annotation in the string.
    if text[start:start+len(word)] != word:
        raise ValueError('incorrect annotation offset')
    return word, reading, text[max(start-2, 0):start+len(word)+2]


def find_windows(needles, sentences):
    # Literal substring check that cannot cross sentence boundaries.
    root = {}
    for word in needles:
        node = root
        for c in word:
            node = node.setdefault(c, {})
        node[None] = word
    found = set()
    for s in sentences:
        for i, c in enumerate(s):
            node = root.get(c)
            while node:
                if None in node:
                    found.add(node[None])
                i += 1
                if i >= len(s):
                    break
                node = node.get(s[i])
    return found


def reference_sentences(plain, development):
    with plain.open(encoding='utf-8-sig') as f:
        for line in f:
            yield line.rstrip('\r\n')
    for _, _, gold, _ in development:
        yield from gold.split(' || ')


def summarize(items, tags):
    totals = score(items)
    readings = collections.Counter()
    previous, current = 0, 0
    for (_, _, gold, word), before, after in items:
        reading = tags[gold][1]
        previous += word in before
        current += word in after
        readings[reading] += int(right(gold, after)) - int(right(gold, before))
    totals['contains_mark'] = dict(old=previous, new=current)
    totals['by_mark_reading'] = dict(n=len(readings), more=sum(v > 0 for v in readings.values()),
                                     equal=sum(v == 0 for v in readings.values()),
                                     fewer=sum(v < 0 for v in readings.values()))
    return totals


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--work', type=Path, default=ROOT / 'build/lab')
    p.add_argument('--plain', type=Path)
    p.add_argument('--out', type=Path)
    a = p.parse_args()
    plain = a.plain or (a.work / 'training/plain.txt')
    if hashlib.sha256(plain.read_bytes()).hexdigest() != PLAIN_SHA256:
        p.error('unexpected source text')
    development = list(selected(a.work))
    tags = annotated()
    seen = {label[1] for group, _, gold, _ in development if group == 'h6dev'
            if (label := first_mark(gold, tags))}
    rows = get_rows('h6test', a.work)
    marked = {gold: first_mark(gold, tags) for _, _, gold, word in rows if word}
    if any(marked[gold][0] != word for _, _, gold, word in rows if word):
        p.error('target mismatch')
    windows = {entry[2] for entry in marked.values()}
    matches = find_windows(windows, reference_sentences(plain, development))
    study = dict(input_sha256=hashlib.sha256(''.join('\t'.join(row)+'\n' for row in rows).encode()).hexdigest(),
                 plain_sha256=PLAIN_SHA256, development_rows=len(development),
                 development_mark_readings=len(seen), total=len(rows), runs={})
    for ms in (0, 1):
        old, new = (simulated(a.work / (t + str(ms)) / 'h6test.txt', rows) for t in ('base', 'final'))
        groups = collections.defaultdict(list)
        for row, old_text, new_text in zip(rows, old, new, strict=True):
            if not row[3]:
                continue
            _, reading, window = marked[row[2]]
            item = row, old_text, new_text
            groups['marked'].append(item)
            groups['seen_reading' if reading in seen else 'other_reading'].append(item)
            groups['seen_window' if window in matches else 'other_window'].append(item)
        study['runs'][ms] = {name: summarize(items, marked) for name, items in groups.items()}
        for name, s in study['runs'][ms].items():
            print(ms, name, s['n'], s['old'], s['new'], s['by_mark_reading'])
    if a.out:
        a.out.write_text(json.dumps(study, indent=2) + '\n', encoding='utf8')


if __name__ == '__main__':
    main()
