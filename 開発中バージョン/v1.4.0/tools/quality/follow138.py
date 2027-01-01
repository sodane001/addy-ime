"""Replay development examples after a commitment and with repeated readings.

No personal profile or Microsoft IME. The 'continued' column specifies an
exact committed prefix. 'together' examples are always converted in one go.
"""
import argparse
import collections
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(HERE))
from compare import norm


def prepare():
    rows = []
    for line in (HERE / 'follow138.tsv').read_text(encoding='utf8').splitlines():
        _, kana, gold, tags = line.split('\t')
        if tags == 'together':
            rows.append(('together', kana, gold, '', ''))
            continue
        label, reading, prefix = tags.split('|')
        if label != 'continued' or not reading or not prefix or not kana.startswith(reading) or not gold.startswith(prefix):
            raise ValueError('invalid commitment')
        for mode in ('left', 'surface', 'cut'):
            rows.append((mode, kana[len(reading):], gold[len(prefix):], prefix, '' if mode == 'surface' else reading))
    return rows


def run(exe, dictionary, items):
    env = dict(os.environ)
    for key in ('ADDY_TUNE', 'CTX_FULL', 'CTX_LAST'):
        env.pop(key, None)
    result = {}
    with tempfile.TemporaryDirectory() as tmp:
        src = Path(tmp) / 'in.tsv'
        out = Path(tmp) / 'out.tsv'
        for cut in (False, True):
            indices = [i for i, r in enumerate(items) if (r[0] == 'cut') == cut]
            lines = []
            for i in indices:
                mode, kana, gold, prefix, reading = items[i]
                lines.append('\t'.join((kana, '', prefix, prefix, reading)))
            src.write_text('\n'.join(lines) + '\n', encoding='utf8', newline='\n')
            args = [exe.resolve(), dictionary.resolve(), src, out, '0']
            if cut:
                args.append('cut')
            if out.exists():
                out.unlink()
            subprocess.run(args, check=True, env=env, stdout=subprocess.DEVNULL, creationflags=0x08000000)
            data = out.read_text(encoding='utf8').splitlines()
            for i, line in zip(indices, data, strict=True):
                text, size, _ = line.split('\t')
                if not text or int(size) < 1:
                    raise ValueError('empty conversion')
                result[i] = text
    return result


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('base', type=Path)
    p.add_argument('current', type=Path)
    p.add_argument('--old-dict', type=Path, default=ROOT.parent / 'v1.3.7' / 'dict')
    p.add_argument('--dict', type=Path, default=ROOT / 'dict')
    p.add_argument('--details', action='store_true')
    p.add_argument('--out', type=Path)
    args = p.parse_args()
    items = prepare()
    prev = run(args.base, args.old_dict, items)
    now = run(args.current, args.dict, items)
    summary = collections.defaultdict(lambda: dict(n=0, before=0, after=0, improved=0, regressed=0))
    for i, (mode, kana, gold, prefix, reading) in enumerate(items):
        a, b = norm(prev[i]) == norm(gold), norm(now[i]) == norm(gold)
        totals = summary[mode]
        totals['n'] += 1
        totals['before'] += a
        totals['after'] += b
        totals['improved'] += b > a
        totals['regressed'] += a > b
        if args.details and (not b or a != b):
            print(mode, prefix + '|' + kana, gold, prev[i], now[i], sep='\t')
    for mode, stats in summary.items():
        print(mode, stats)
    if args.out:
        args.out.write_text(json.dumps(summary, indent=2) + '\n', encoding='utf8', newline='\n')


if __name__ == '__main__':
    main()
