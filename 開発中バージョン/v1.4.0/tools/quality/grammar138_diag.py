"""Compare the v1.3.8 grammar development examples with Space-key simulators.

Build tools/sim/sim.cpp with IsolatedTest.h as usual. The last three suites
contain synthetic contrasts, ambiguous fragments and selected training
examples. They measure local changes and are not independent evaluations.
"""
from __future__ import annotations

import argparse
from dataclasses import dataclass
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
from compare import right

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
SUITES = ('grammar138', 'grammar138_gear', 'grammar138_units', 'grammar138_dialogcheck')


@dataclass(frozen=True)
class Example:
    raw: str
    reading: str
    gold: str
    category: str


def load(suite: str) -> list[Example]:
    path = HERE / (suite + '.tsv')
    rows = [Example(*line.split('\t')) for line in path.read_text(encoding='utf-8-sig').splitlines() if line]
    if not rows or any(not r.raw or not r.reading or not r.gold for r in rows):
        raise ValueError(f'Invalid examples in {path}')
    return rows


def run(exe, dictionary, tune, rows, source, result):
    # sim defaults to Microsoft IME on. Pass zero explicitly and keep
    # environment tuning separate for the candidate and reference.
    cmd = [exe.resolve(), dictionary.resolve(), source, result, '0']
    p = subprocess.run(cmd, check=True, capture_output=True, env=dict(os.environ, ADDY_TUNE=tune))
    if b'kana_mismatch=0' not in p.stdout:
        raise RuntimeError(p.stdout.decode('utf-8', 'replace') + p.stderr.decode('utf-8', 'replace'))
    converted = [line.split('\t', 4) for line in result.read_text(encoding='utf-8-sig').splitlines()]
    if len(converted) != len(rows):
        raise ValueError(f'{exe} returned {len(converted)} of {len(rows)} examples')
    out = []
    for i, (row, fields) in enumerate(zip(rows, converted), 1):
        if len(fields) < 4 or fields[:3] != [row.raw, row.reading, row.gold]:
            raise ValueError(f'Unexpected simulator output at row {i}')
        out.append(fields[3])
    return out


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('sim', type=Path)
    p.add_argument('--dict', default=ROOT / 'dict', type=Path)
    p.add_argument('--reference', type=Path)
    p.add_argument('--reference-dict', type=Path)
    p.add_argument('--tune', default='')
    p.add_argument('--show-regressions', action='store_true')
    a = p.parse_args()
    if not a.reference and (a.reference_dict or a.show_regressions):
        p.error('--reference is required for comparisons')
    groups = {suite: load(suite) for suite in SUITES}
    rows = [row for group in groups.values() for row in group]
    work = ROOT / 'build/lab/grammar'
    work.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=work, prefix='grammar-', suffix='.in', delete=False) as f:
        source = Path(f.name)
    result = source.with_suffix('.out')
    try:
        source.write_bytes(''.join(f'{r.raw}\t{r.reading}\t{r.gold}\n' for r in rows).encode('utf-8'))
        after = run(a.sim, a.dict, a.tune, rows, source, result)
        if a.reference:
            result.unlink()
            before = run(a.reference, a.reference_dict or a.dict, '', rows, source, result)
    finally:
        result.unlink(missing_ok=True)
        source.unlink(missing_ok=True)
    start = 0
    for suite, group in groups.items():
        hits = gains = losses = 0
        for i, row in enumerate(group, start):
            ok = right(row.gold, after[i])
            hits += int(ok)
            if not a.reference:
                continue
            prior = right(row.gold, before[i])
            gains += int(ok and not prior)
            losses += int(prior and not ok)
            if a.show_regressions and prior and not ok:
                print(suite, row.category, row.reading, before[i], after[i], sep='\t')
        delta = f'{hits-gains+losses} -> {hits} (+{gains}/-{losses})' if a.reference else str(hits)
        print(f'{suite}  n={len(group)}  correct={delta}')
        start += len(group)


if __name__ == '__main__':
    main()
