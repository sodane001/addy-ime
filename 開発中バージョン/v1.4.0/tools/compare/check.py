"""Compare the viewer's native processes to the saved Space conversions.

Run the Addy-only comparison in ../quality/README.md first. The workers only
receive the romaji column. This test does not use the system keyboard.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools' / 'quality'))
from compare import SETS, get_rows


def check(tag, revision, work, suites):
    prompts, expected = [], []
    for suite in suites:
        path = work / tag / (suite + '.txt')
        refs = path.read_text(encoding='utf8').splitlines()
        rows = [r for name in SETS[suite] for r in get_rows(name, work)]
        for (raw, kana, *_), line in zip(rows, refs, strict=True):
            saved, surface = line.split('\t')
            if saved != kana:
                raise ValueError(suite + ' contains a different reading')
            prompts.append(raw)
            expected.append((kana, surface))
    payload = ''.join(word + '\n' for word in prompts).encode('utf8')
    tool = ROOT / 'build' / 'compare' / f'Convert{revision}.exe'
    p = subprocess.run([tool, ROOT / 'build' / 'bin'], input=payload, check=True,
                       env=dict(os.environ, ADDY_TUNE=''), timeout=2400,
                       creationflags=0x08000000, capture_output=True)
    errors, clauses = [], 0
    for i, (ref, raw) in enumerate(zip(expected, p.stdout.decode('utf8').splitlines(), strict=True), 1):
        obj = json.loads(raw)
        parts = obj.get('parts', [])
        outputs = (obj.get('kana'), ''.join(part['items'][0] for part in parts))
        clauses += len(parts)
        if outputs != ref or any(not 1 <= len(s['items']) <= 9 for s in parts):
            errors.append((i, obj.get('error'), ref, outputs))
    if errors or p.stderr:
        raise ValueError(revision, len(errors), errors[:3], p.stderr[:80])
    return dict(inputs=len(prompts), clauses=clauses, prompts_sha256=hashlib.sha256(payload).hexdigest(),
                reading_or_top_differences=len(errors))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--lab', type=Path, default=ROOT / 'build' / 'lab')
    parser.add_argument('--suite', default='short137,long137,short138,long138,senses138')
    parser.add_argument('--out', type=Path)
    args = parser.parse_args()
    sets = args.suite.split(',')
    with ThreadPoolExecutor(2) as pool:
        jobs = {rev: pool.submit(check, tag, rev, args.lab, sets)
                for rev, tag in [('137', 'base0'), ('138', 'final0')]}
        report = dict(suites=sets, ms=0, results={rev: job.result() for rev, job in jobs.items()})
    print(report)
    if args.out:
        args.out.write_text(json.dumps(report, indent=2) + '\n', encoding='utf8')


if __name__ == '__main__':
    main()
