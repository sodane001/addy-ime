"""Compare two isolated Addy builds on lexical development examples.

These examples informed the implementation. They do not estimate accuracy
on new sentences. The spelling inventory is checked for coverage only.
"""
import argparse
import json
from pathlib import Path
import sys
import tempfile
from types import SimpleNamespace

sys.path.insert(0, str(Path(__file__).resolve().parent))
from compare import execute, right

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / 'tools/sim'))
from kana2romaji import conv


def suites():
    for key in ('lex138', 'lex138_repeats', 'lex138_guards', 'lex138_devices'):
        text = (HERE / (key + '.tsv')).read_text(encoding='utf-8-sig')
        rows = [row.split('\t') for row in text.splitlines() if row]
        if not rows or any(len(row) != 4 for row in rows):
            raise ValueError('invalid input ' + key)
        yield key, rows
    path = ROOT / 'dict/src/usage_v138/lex_vocab.tsv'
    terms = [line.split('\t') for line in path.read_text(encoding='utf-8-sig').splitlines()
             if line and not line.startswith('#')]
    yield 'lex138_vocabulary', [
        (conv(yomi + ending), yomi + ending, word + ending, '追加語')
        for yomi, word in terms for ending in ('', 'を', 'の', 'です')
    ]


def replay(exe, dictionary, work, key, rows, tune, jobs):
    settings = SimpleNamespace(exe=exe.resolve(), dict=dictionary.resolve(),
                               tune=tune, jobs=jobs, ms=0, ranks=False)
    found = execute(settings, key, rows, work)
    report = json.loads((work / (key + '.meta.json')).read_text(encoding='utf8'))
    if report['kana_mismatches']:
        raise ValueError('kana mismatch in ' + key)
    return found


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('base', type=Path)
    parser.add_argument('current', type=Path)
    parser.add_argument('--old-dict', type=Path, default=ROOT.parent / 'v1.3.7/dict')
    parser.add_argument('--dict', type=Path, default=ROOT / 'dict')
    parser.add_argument('--jobs', type=int, choices=(1, 2, 3), default=1)
    parser.add_argument('--tune', default='')
    parser.add_argument('--details', action='store_true')
    args = parser.parse_args()
    work = ROOT / 'build/lab/lex'
    work.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=work) as folder:
        for key, rows in suites():
            old = replay(args.base, args.old_dict, Path(folder), key, rows, '', args.jobs)
            new = replay(args.current, args.dict, Path(folder), key, rows, args.tune, args.jobs)
            before = after = improved = regressed = 0
            for row, a, b in zip(rows, old, new, strict=True):
                was, now = right(row[2], a), right(row[2], b)
                before += was
                after += now
                improved += now and not was
                regressed += was and not now
                if args.details and a != b:
                    print(row[1], row[2], a, b, sep='\t')
            print(f'{key} {before} -> {after} / {len(rows)} (+{improved}, -{regressed})')


if __name__ == '__main__':
    main()
