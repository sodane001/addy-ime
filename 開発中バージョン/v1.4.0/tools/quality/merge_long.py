"""Reassemble a split run (shorttest + long0..long3) in original test order.

Checks the reading of every row. No engine predictions or scores are changed.
"""
import argparse
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from compare import ROOT, SETS, get_rows


def assemble(work, folder):
    suites = ['shorttest'] + [f'long{i}' for i in range(4)]
    lines = [(folder / (k+'.txt')).read_text(encoding='utf8').splitlines() for k in suites]
    rows = [r for k in SETS['test'] for r in get_rows(k, work)]
    cursor = [0] * 5
    result, long_index = [], 0
    for row in rows:
        which = 0
        if len(row[1]) > 12:
            which = 1 + long_index % 4
            long_index += 1
        pos = cursor[which]
        if pos >= len(lines[which]) or lines[which][pos].partition('\t')[0] != row[1]:
            raise ValueError(f'{suites[which]} at row {pos+1} is missing or has another reading')
        result.append(lines[which][pos])
        cursor[which] += 1
    if any(n != len(v) for n, v in zip(cursor, lines)):
        raise ValueError('unexpected trailing rows')
    target = folder / 'test.txt'
    text = ''.join(s + '\n' for s in result)
    if target.exists() and target.read_text(encoding='utf8') != text:
        raise ValueError(f'existing results differ in {target}')
    if not target.exists():
        target.write_text(text, encoding='utf8', newline='\n')
    print(folder.name, cursor, len(result), 'readings checked')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('tag')
    parser.add_argument('--ms', type=int, choices=[0, 1], default=1)
    parser.add_argument('--work', type=Path, default=ROOT/'build/lab')
    args = parser.parse_args()
    assemble(args.work, args.work/(args.tag+str(args.ms)))
