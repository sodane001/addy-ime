"""Exercise commit, Ctrl+Backspace and partial commits in a writable test document.

A synthetic selection is surrounded by fixed text, including supplementary
Unicode characters. The test never registers an IME or sends keys to Windows.
"""
import argparse
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
from pathlib import Path
import sys
import tempfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from live138 import ROOT, collect, replay, right


def summarize(rows, output):
    counts = {}
    for number, ((name, _, _, target, _), fields) in enumerate(zip(rows, output, strict=True), 1):
        if len(fields) != 9 or fields[0] != str(number) or not set(fields[2:]) <= {'0', '1'}:
            raise ValueError(f'unexpected editor record at row {number}')
        recorded, restored, partial, sample, fallback, replace, same = map(int, fields[2:])
        if (sample, fallback, replace) != ((number-1) % 32 == 0, number % 2 == 0, number % 4 < 2):
            raise ValueError(f'unexpected editor scenario at row {number}')
        counts.setdefault(name, Counter()).update(
            n=1, preview_enter_correct=right(target, fields[1]),
            recorded_mismatch=1-recorded, reopened_mismatch=1-restored,
            partial_commit=partial, extra_checks=sample, query_fallback=fallback,
            selection_replaced=replace, unchanged_after_reopen=same)
    return counts


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--suite', default='short137,long137,short138,long138,senses138')
    p.add_argument('--ms', type=int, choices=(0, 1), default=0)
    p.add_argument('--verify-server', action='store_true')
    p.add_argument('--out', type=Path)
    args = p.parse_args()
    if args.ms and args.verify_server:
        p.error('The server comparison requires --ms 0')
    rows = list(collect(args.suite.split(','), False))
    with tempfile.TemporaryDirectory(prefix='AddyEditor-') as temp:
        folder = Path(temp)
        source = folder / 'input.tsv'
        source.write_text(''.join(raw + '\t' + kana + '\n' for _, raw, kana, _, _ in rows),
                          encoding='utf8', newline='\n')
        report = dict(old='1.3.7', current='1.3.8', ms=args.ms,
                      input_sha256=hashlib.sha256(source.read_bytes()).hexdigest())
        with ThreadPoolExecutor(1 if args.ms else 2) as pool:
            jobs = {tag: pool.submit(replay, root, tag, source, folder, editor=True,
                                     ms=args.ms, verify_server=args.verify_server)
                    for tag, root in [('base', ROOT.parent / 'v1.3.7'), ('final', ROOT)]}
            for tag, job in jobs.items():
                report[tag] = summarize(rows, job.result())
                total = sum(report[tag].values(), Counter())
                print(tag, total, flush=True)
                if tag == 'final' and (total['recorded_mismatch'] or total['reopened_mismatch']):
                    raise RuntimeError('unexpected reading after commit or undo')
        if args.verify_server:
            report['private_server_identical'] = True
        if args.out:
            args.out.write_text(json.dumps(report, indent=2) + '\n', encoding='utf8')


if __name__ == '__main__':
    main()
