"""Check preview + Enter and Space + Enter on the same 3-part readings.

The segmentation comes from old word statistics, without access to answers.
Each text service accumulates its own conversions inside one mock input field.
The executable receives only romaji and kana, never targets or suite labels.
"""
import argparse
import collections
import hashlib
import json
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import sys
import tempfile

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent / 'quality')]
from live138 import LAB, ROOT, SETS, get_rows, replay
from sequence138 import BASE, divide, segment, score
from kana2romaji import conv


def unpack(records, n):
    if len(records) != n:
        raise ValueError('incomplete replay')
    for index, fields in enumerate(records, 1):
        if len(fields) != 7 or fields[0] != str(index) or not all(fields):
            raise ValueError(f'bad output row {index}')
        yield fields[1:4], fields[4:7]


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--units', type=Path, default=LAB / 'units.exe')
    p.add_argument('--suite', default='test,h6test,long138,senses138')
    p.add_argument('--out', type=Path)
    args = p.parse_args()
    names = args.suite.split(',')
    if len(set(names)) != len(names):
        p.error('duplicate suites')
    original = [(s, r[1], r[2]) for s in names for key in SETS[s] for r in get_rows(key, LAB)]
    with tempfile.TemporaryDirectory(prefix='AddyCommits-') as tmp:
        folder = Path(tmp)
        rows = [(s, parts, gold)
                for (s, kana, gold), fields in zip(original, segment(args, folder, original), strict=True)
                if (parts := divide(kana, fields, 3))]
        if not rows:
            p.error('no suitable readings')
        source = folder / 'input.tsv'
        source.write_text(''.join('\t'.join(x for part in parts for x in (conv(part), part)) + '\n'
                                  for _, parts, _ in rows), encoding='utf8', newline='\n')
        digest = hashlib.sha256(json.dumps(rows, separators=(',', ':'), ensure_ascii=False).encode('utf8'))
        report = dict(old='1.3.7', current='1.3.8', ms=0, commits=3, input_sha256=digest.hexdigest(),
                      keys_sha256=hashlib.sha256(source.read_bytes()).hexdigest())
        print(f'3 parts, {len(rows)} rows, {digest.hexdigest()}', flush=True)
        with ThreadPoolExecutor(2) as pool:
            a = pool.submit(replay, BASE, 'base', source, folder, commits=True)
            b = pool.submit(replay, ROOT, 'final', source, folder, commits=True)
            before, after = [list(unpack(task.result(), len(rows))) for task in [a, b]]
        for i, name in enumerate(('preview', 'space')):
            report[name] = score(rows, [v[i] for v in before], [v[i] for v in after])
            print(name, {s: d['new'] - d['old'] for s, d in report[name].items()}, flush=True)
        report['same_output'] = {}
        for version, records in [('old', before), ('new', after)]:
            matches = collections.Counter()
            for (s, _, _), (shown, explicit) in zip(rows, records, strict=True):
                matches[s] += ''.join(shown) == ''.join(explicit)
            report['same_output'][version] = matches
    if args.out:
        args.out.write_text(json.dumps(report, ensure_ascii=False, indent=2) + '\n', encoding='utf8')


if __name__ == '__main__':
    main()
