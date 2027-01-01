"""Measure the Space path on the same PC, interleaving old and new engines."""
import argparse
import hashlib
import json
from pathlib import Path
import os
import re
import statistics
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('ref', type=Path)
    parser.add_argument('current', type=Path)
    parser.add_argument('--old-dict', type=Path, default=ROOT.parent / 'v1.3.7/dict')
    parser.add_argument('--dict', type=Path, default=ROOT / 'build/bin')
    parser.add_argument('--input', type=Path, default=ROOT / 'tools/sim/input24.tsv')
    parser.add_argument('--cycles', type=int, default=2, help='ABBA cycles, two runs per version per cycle')
    parser.add_argument('--ms', type=int, choices=(0, 1), default=0, help='enable local MS-IME assistance')
    parser.add_argument('--out', type=Path, help='write per-run times and summary statistics')
    args = parser.parse_args()
    if args.cycles <= 0:
        parser.error('cycles must be positive')
    env = os.environ.copy()
    env.pop('ADDY_TUNE', None)
    env.pop('ADDY_CHECK_LISTS', None)
    env.pop('ADDY_CHECK_FIXED_TIME', None)
    sources = [(args.ref.resolve(), args.old_dict), (args.current.resolve(), args.dict)]
    times = [[], []]
    runs = []
    rows = len([s for s in args.input.read_text(encoding='utf-8-sig').splitlines() if s])
    with tempfile.TemporaryDirectory(prefix='AddyTiming-') as folder:
        out = Path(folder) / 'out.tsv'
        for i in (0, 1, 1, 0) * args.cycles:
            exe, tables = sources[i]
            p = subprocess.run([exe, tables, args.input, out, str(args.ms)], env=env,
                               check=True, capture_output=True, creationflags=0x4000)
            info = p.stdout.decode('ascii').strip()
            m = re.fullmatch(rf'sentences=(\d+) kana_mismatch=0 avg_space_ms=([0-9.]+) msime={args.ms}'
                             r'(?:\r?\np50=([0-9.]+) p95=([0-9.]+) p99=([0-9.]+))?', info)
            if not m or int(m[1]) != rows or p.stderr:
                raise ValueError(f'Unexpected replay result: {info} {p.stderr[:300]!r}')
            latency = dict(mean=float(m[2]))
            if m[3] is not None:
                p50, p95, p99 = map(float, m.group(3, 4, 5))
                if not 0 <= p50 <= p95 <= p99:
                    raise ValueError('Invalid percentile ordering')
                latency.update(p50=p50, p95=p95, p99=p99)
            if runs and latency.keys() != runs[0]['ms'].keys():
                raise ValueError('Use the same timing flags for both builds')
            runs.append(dict(version=['1.3.7','1.3.8'][i], ms=latency))
            times[i].append(float(m[2]))
            print(exe.name, info, flush=True)
    ref, new = map(statistics.median, times)
    print(f'{args.input.name}, {rows} sentences, median of {len(times[0])} per-run means')
    print(f'v1.3.7 {ref:.4f} ms, v1.3.8 {new:.4f} ms, difference {new-ref:+.4f} ms')
    if args.out:
        medians = {version: {k: round(statistics.median(row['ms'][k] for row in runs if row['version']==version),6)
                             for k in runs[0]['ms']} for version in ['1.3.7','1.3.8']}
        obj = dict(input=args.input.name, sha256=hashlib.sha256(args.input.read_bytes()).hexdigest(),
                   n=rows, ms_ime=bool(args.ms), cycles=args.cycles, runs=runs, median_ms=medians)
        args.out.write_text(json.dumps(obj, indent=2)+'\n', encoding='utf8')


if __name__ == '__main__':
    main()
