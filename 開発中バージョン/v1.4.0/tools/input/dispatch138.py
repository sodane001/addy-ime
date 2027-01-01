"""Recheck aggregate conversion counts via synthetic TSF key events.

Run after compare.py using the same MS-IME option. Simulate only Shift on
question and exclamation marks. No keyboard states are read from Windows.
"""
import argparse
import collections
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
from pathlib import Path
import sys
import tempfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from live138 import ROOT, collect, replay, right


def summarize(rows, results, index):
    counters = collections.defaultdict(collections.Counter)
    for number, ((name, raw, _, target, references), fields) in enumerate(zip(rows, results, strict=True), 1):
        sample = (number-1) % 32 == 0
        if len(fields) != (10 if sample else 8) or fields[0] != str(number):
            raise ValueError('incomplete output')
        c = counters[name]
        c['n'] += 1
        c['keys_per_pass'] += len(raw)
        c['pause_reading_n'] += int(fields[-2])
        c['immediate_correct'] += right(target, fields[1])
        c['immediate_commit_reading_mismatch'] += fields[2] != '1'
        c['preview_correct'] += right(target, fields[-3])
        c['preview_enter_correct'] += right(target, fields[3])
        c['preview_changed_on_enter'] += fields[-3] != fields[3]
        c['preview_commit_reading_mismatch'] += fields[4] != '1'
        c['immediate_diff_from_sim'] += fields[1] != references[index]
        c['same'] += fields[1] == fields[3]
        if sample:
            c['space_after_preview_sample'] += 1
            c['cycled_first_clause'] += int(fields[-1])
            c['after_space_commit_reading_mismatch'] += fields[6] != '1'
    return dict(counters)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--suite', default='test,h6test,short138,long138,senses138')
    parser.add_argument('--ms', type=int, choices=(0, 1), default=0)
    parser.add_argument('--verify-server', action='store_true',
                        help='also replay both versions via separate test servers and require identical output')
    parser.add_argument('--out', type=Path)
    args = parser.parse_args()
    if args.ms and args.verify_server:
        parser.error('The server equivalence check requires --ms 0')
    rows = list(collect(args.suite.split(','), True, args.ms))
    with tempfile.TemporaryDirectory(prefix='AddyKeys-') as temp:
        folder = Path(temp)
        source = folder / 'input.tsv'
        source.write_text(''.join(raw+'\t'+kana+'\n' for _, raw, kana, _, _ in rows),
                          encoding='utf8', newline='\n')
        report = dict(old='1.3.7', current='1.3.8', ms=args.ms, input_sha256=hashlib.sha256(source.read_bytes()).hexdigest())
        with ThreadPoolExecutor(1 if args.ms else 2) as pool:
            tasks = [pool.submit(replay, root, tag, source, folder, keys=True, ms=args.ms, verify_server=args.verify_server)
                     for root, tag in [(ROOT.parent/'v1.3.7','base'), (ROOT,'final')]]
            for i, task in enumerate(tasks):
                stats = summarize(rows, task.result(), i)
                report[['base', 'final'][i]] = stats
                print(i, sum(stats.values(), collections.Counter()), flush=True)
        if args.verify_server:
            report['private_server_identical'] = True
        if args.out:
            args.out.write_text(json.dumps(report, indent=2) + '\n', encoding='utf8')


if __name__ == '__main__':
    main()
