"""Compare multi-commit sentences without feeding the engine correct answers.

Common commit boundaries are selected on the unlabelled kana with v1.3.7's
statistical dictionary. Each engine sees its own previous top results, including
mistakes, and never sees future text. The unit of scoring is a whole sentence.
"""
import argparse
import collections
import concurrent.futures
import hashlib
import itertools
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from compare import ROOT, SETS, get_rows, right

BASE = ROOT.parent / 'v1.3.7'
LAB = ROOT / 'build/lab'
KANA = re.compile('[ぁ-ゖー]')
SEPARATOR = '\x1f'


def write(path, lines):
    path.write_text(''.join(s + '\n' for s in lines), encoding='utf8', newline='\n')


def segment(a, folder, sources):
    src, dst = folder / 'kana.tsv', folder / 'units.tsv'
    write(src, (f'{i}\t{r}\t_' for i, (_, r, _) in enumerate(sources)))
    subprocess.run([a.units.resolve(), BASE / 'dict', src, dst, '--reading-only'],
                   check=True, creationflags=0x08000000)
    for row, line in zip(sources, dst.read_text(encoding='utf8').splitlines(), strict=True):
        fields = line.split('\t') if line else []
        if fields and (not all(fields) or ''.join(fields) != row[1]):
            raise ValueError('statistical segmentation lost part of a reading')
        yield fields


def divide(reading, fields, count):
    # Short segments can contain only a particle. Group neighboring segments to
    # require at least three kana per commit. Reject cuts before punctuation.
    if not re.fullmatch('[ぁ-ゖー][ぁ-ゖー、]*[。！？]?', reading) or len(reading) > 80:
        return
    valid = [i for i in itertools.accumulate(map(len, fields[:-1])) if KANA.fullmatch(reading[i])]
    kana = list(itertools.accumulate((int(bool(KANA.fullmatch(c))) for c in reading), initial=0))
    best = None
    for cuts in itertools.combinations(valid, count-1):
        bounds = (0, *cuts, len(reading))
        if any(kana[j]-kana[i] < 3 for i, j in itertools.pairwise(bounds)):
            continue
        distance = sum((count*pos - (k+1)*len(reading))**2 for k, pos in enumerate(cuts))
        if best is None or distance < best[0]:
            best = distance, bounds
    if best:
        return [reading[i:j] for i, j in itertools.pairwise(best[1])]


def replay(tag, exe, tables, rows, count, folder):
    dst, src = folder / (tag + '.out'), folder / (tag + '.in')
    env = dict(os.environ, ADDY_TUNE='')
    env.pop('CTX_LAST', None)
    results = [[] for _ in rows]
    for step in range(count):
        def inputs():
            for (_, readings, _), texts in zip(rows, results, strict=True):
                if len(texts) != step:
                    raise ValueError('commit count mismatch')
                yield '\t'.join((readings[step], '_', texts[-1] if texts else '',
                                 SEPARATOR.join(texts), SEPARATOR.join(readings[:step])))
        write(src, inputs())
        p = subprocess.run([exe.resolve(), tables, src, dst, '0'], check=True, env=env,
                           capture_output=True, creationflags=0x08000000)
        if p.stderr or not p.stdout.startswith(f'{len(rows)} clauses,'.encode('ascii')):
            raise RuntimeError((p.stdout[:200], p.stderr[:200]))
        with dst.open(encoding='utf8') as stream:
            for texts, line in zip(results, stream, strict=True):
                text, size, _ = line.rstrip('\n').split('\t')
                if not text or int(size) < 1 or SEPARATOR in text:
                    raise ValueError('invalid conversion')
                texts.append(text)
        print(f'{tag} {step+1}/{count} complete, {len(rows)} commits', flush=True)
    return results


def score(rows, before, after):
    totals = collections.defaultdict(lambda: dict(n=0, old=0, new=0, improved=0, regressed=0,
                                                 changed=0, exact_old=0, exact_new=0,
                                                 same_history=0, improved_same_history=0,
                                                 regressed_same_history=0))
    for (suite, readings, gold), left, right_side in zip(rows, before, after, strict=True):
        a, b = ''.join(left), ''.join(right_side)
        if len(left) != len(readings) or len(right_side) != len(readings):
            raise ValueError('missing commit')
        same = left[:-1] == right_side[:-1]
        ok_a, ok_b = right(gold, a), right(gold, b)
        t = totals[suite]
        t['n'] += 1
        t['old'] += ok_a
        t['new'] += ok_b
        t['improved'] += ok_b and not ok_a
        t['regressed'] += ok_a and not ok_b
        t['changed'] += a != b
        t['exact_old'] += a in gold.split(' || ')
        t['exact_new'] += b in gold.split(' || ')
        t['same_history'] += same
        t['improved_same_history'] += same and ok_b and not ok_a
        t['regressed_same_history'] += same and ok_a and not ok_b
    return dict(totals)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--units', type=Path, default=LAB / 'units.exe')
    p.add_argument('--ref', type=Path, default=LAB / 'clauses_base.exe')
    p.add_argument('--current', type=Path, default=LAB / 'clauses_final.exe')
    p.add_argument('--suite', default='test,h6test,long138,senses138')
    p.add_argument('--parts', type=int, choices=(2, 3), nargs='+', default=[2, 3])
    p.add_argument('--out', type=Path)
    a = p.parse_args()
    if len(set(a.suite.split(','))) != len(a.suite.split(',')):
        p.error('duplicate suites')
    sources = [(name, r[1], r[2]) for name in a.suite.split(',')
               for key in SETS[name] for r in get_rows(key, LAB)]
    report = dict(old='1.3.7', current='1.3.8', ms=0, source_rows=collections.Counter(r[0] for r in sources),
                  boundary='unconstrained statistical clauses, minimum 3 kana, nearest even cuts', runs={})
    with tempfile.TemporaryDirectory(prefix='AddySequence-') as temp:
        folder = Path(temp)
        segmented = list(segment(a, folder, sources))
        for count in a.parts:
            rows = [(s, groups, gold) for (s, reading, gold), fields in zip(sources, segmented, strict=True)
                    if (groups := divide(reading, fields, count))]
            if not rows:
                raise ValueError('no suitable readings')
            digest = hashlib.sha256(json.dumps(rows, separators=(',', ':'), ensure_ascii=False).encode('utf8'))
            with concurrent.futures.ThreadPoolExecutor(2) as pool:
                base = pool.submit(replay, 'base', a.ref, BASE/'dict', rows, count, folder)
                final = pool.submit(replay, 'final', a.current, ROOT/'dict', rows, count, folder)
                scores = score(rows, base.result(), final.result())
            for name, metrics in scores.items():
                print(count, name, metrics, flush=True)
            report['runs'][count] = dict(input_sha256=digest.hexdigest(), suites=scores)
    if a.out:
        a.out.write_text(json.dumps(report, ensure_ascii=False, indent=2) + '\n', encoding='utf8')


if __name__ == '__main__':
    main()
