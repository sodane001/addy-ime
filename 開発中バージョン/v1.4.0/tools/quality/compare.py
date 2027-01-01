"""Replay Space with each engine's own clause API and compare v1.3.7 with v1.3.8.

Use --suite dev while iterating; check/test/h6test are count-only.
Run from the v1.3.8 directory. Existing input files and score.norm aren't edited.
"""
import argparse
import collections
import concurrent.futures
from functools import lru_cache
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[2]
SIM = ROOT / 'tools/sim'
sys.path.insert(0, str(SIM))
from score import norm as original_norm
norm = lru_cache(maxsize=200000)(original_norm)
SETS = {
    'dev': [22, '_blind_p2', 24, 28, 33],
    'check': [26, 30, 32, 35, 37, 39],
    'test': [4, 6, 8, 10, 12, 14, 16, 21, 23, 25, 27, 31, 36, 29, 38, 34, 40],
    'daily': ['', 2, 3],
    # Historical tuning sets are useful for detecting regressions. Older
    # usage tables include them, so keep them separate from the test scores.
    'legacy': [5, 7, 9, 11, 13, 15, 17, 18, 19, 20], 'numbers': ['_num'],
    'h6dev': ['h6dev'], 'h6test': ['h6test'],
    'contrast': ['contrast'], 'independent': ['independent'], 'examples': ['examples'],
    'shortblind': ['shortblind'], 'shorttest': ['shorttest'], 'shortdev': ['shortdev'],
    'h6short': ['h6short'], 'h6sample': ['h6sample'], 'forms': ['forms'],
    'shortchallenge': ['shortchallenge'], 'blind136': ['blind136'], 'senses136': ['senses136'],
    'lexcheck': ['lexcheck'], 'coverage136': ['coverage136'], 'coverage137': ['coverage137'],
    **{k:[k] for k in ('short137','long137','chatdev137','neutral137','suffixdev137',
                       'short138','long138','senses138')},
    **{f'long{i}': [f'long{i}'] for i in range(4)}
}


def right(gold, surface, normalize=norm):
    return any(normalize(surface) == normalize(g) for g in gold.split(' || '))


def get_rows(key, work):
    if key in ('long0', 'long1', 'long2', 'long3'):
        return [r for k in SETS['test'] for r in get_rows(k, work) if len(r[1]) > 12][int(key[-1])::4]
    if key == 'h6sample':
        return get_rows('h6test', work)[::10]
    if key in ('lexcheck', 'coverage136', 'coverage137'):
        # Coverage check only. Keep generated dictionary rows out of the
        # accuracy tests, and never mix the counts with held-out cases.
        from kana2romaji import conv
        folder = ROOT / ('dict/src/usage_v136' if key == 'coverage136' else 'dict/src/usage_v135')
        names = ('conversation136', 'ellipsis') if key == 'coverage136' else ('shortlex', 'chat')
        if key=='coverage137':
            folder, names = ROOT/'dict/src/usage_v137', ('short137',)
        written = {}
        for name in names:
            for line in (folder / (name + '.tsv')).read_text(encoding='utf-8-sig').splitlines():
                key, value = line.split('\t')
                written.setdefault(key, [conv(key), key, value, name])
        return list(written.values())
    if key in ('shorttest', 'shortdev', 'h6short'):
        src = {'shorttest': 'test', 'shortdev': 'dev', 'h6short': 'h6test'}[key]
        return [r for k in SETS[src] for r in get_rows(k, work) if len(r[1]) <= 12]
    if key == 'forms':
        sys.path.insert(0, str(ROOT / 'tools/input'))
        import makeforms
        from kana2romaji import conv
        return [[conv(r), r, s, c] for c, r, s in makeforms.rows()]
    local = ('contrast', 'independent', 'examples', 'shortblind', 'shortchallenge', 'blind136', 'senses136')
    local += ('short137','long137','chatdev137','neutral137','suffixdev137',
              'short138','long138','senses138')
    name = key if key in local + ('h6dev', 'h6test') else f'input{key}'
    folder = work if name.startswith('h6') else ROOT / 'tools/quality' if name in local else SIM
    return [s.split('\t') for s in (folder / (name + '.tsv')).read_text(encoding='utf-8-sig').splitlines() if s.strip()]


def execute(opt, suite, rows, folder):
    folder.mkdir(parents=True, exist_ok=True)
    chunks = min(opt.jobs, len(rows))
    def run(i):
        chunk = rows[i::chunks]
        src, dst = [folder / f'{suite}_{i}.{ext}' for ext in ('in', 'out')]
        src.write_text(''.join('\t'.join(x) + '\n' for x in chunk), encoding='utf8', newline='\n')
        env = dict(os.environ, ADDY_TUNE=opt.tune)
        if opt.ranks:
            env['ADDY_CHECK_LISTS'] = '1'
        else:
            env.pop('ADDY_CHECK_LISTS', None)
        proc = subprocess.run([opt.exe, opt.dict, src, dst, str(opt.ms)], env=env,
                              capture_output=True, creationflags=0x4000, check=True)
        if proc.stderr:
            raise RuntimeError(proc.stderr.decode('utf-8', 'replace'))
        info = proc.stdout.decode('ascii')
        data = [s.split('\t') for s in dst.read_text(encoding='utf8').splitlines()]
        assert len(chunk) == len(data) and all(x[0] == y[0] and x[2] == y[2] for x, y in zip(chunk, data))
        for path in (src, dst):
            path.unlink()
        ranks = [int(x[-1].removeprefix('@')) for x in data] if opt.ranks else []
        return [x[3] for x in data], float(re.search(r'avg_space_ms=([\d.]+)', info)[1]), sum(x[1] != y[1] for x, y in zip(chunk, data)), ranks
    outputs = [None] * len(rows)
    ranks = [None] * len(rows)
    sec, mismatch = 0., 0
    with concurrent.futures.ThreadPoolExecutor(chunks) as pool:
        for i, (chunk, ms, bad, listed) in enumerate(pool.map(run, range(chunks))):
            outputs[i::chunks] = chunk
            if opt.ranks:
                ranks[i::chunks] = listed
            sec += ms * len(chunk)
            mismatch += bad
    print(f' {len(rows)} inputs, {mismatch} kana mismatches, {sec / len(rows):.3f} ms with {chunks} jobs')
    summary = {'kana_mismatches': mismatch, 'n': len(rows)}
    if opt.ranks:
        counts = {k: sum(i <= k for i in ranks) for k in (1, 2, 3, 5, 9)}
        print('  exact with at most one clause changed:', counts)
        assert all((i == 1) == (s in row[2].split(' || ')) for i, s, row in zip(ranks, outputs, rows))
        summary['exact_with_one_change'] = counts
    summary['input_sha256'] = hashlib.sha256(
        ''.join('\t'.join(r) + '\n' for r in rows).encode('utf8')).hexdigest()
    summary['answer_sha256'] = hashlib.sha256(
        ''.join(t + '\n' for t in outputs).encode('utf8')).hexdigest()
    (folder / (suite + '.meta.json')).write_text(json.dumps(summary) + '\n', encoding='utf8')
    return outputs


def evaluate(opt, suite):
    part = [(str(k), get_rows(k, opt.work)) for k in SETS[suite]]
    rows = [r for k, rr in part for r in rr]
    dst = opt.work / (opt.tag + str(opt.ms))
    base = opt.work / (opt.base + str(opt.ms)) if opt.base else dst
    print(suite, opt.tag, f'MS={opt.ms}', end='', flush=True)
    got = execute(opt, suite, rows, dst)
    file = suite + '.txt'
    out = ''.join(x[1] + '\t' + y + '\n' for x, y in zip(rows, got))
    (dst / file).write_text(out, encoding='utf8', newline='\n')
    ref = [s.split('\t') for s in (base / file).read_text(encoding='utf8').splitlines()]
    assert len(ref) == len(rows) and all(x[1] == b[0] for x, b in zip(rows, ref))
    all_stats = collections.Counter()
    changes = []
    offset = 0
    for k, rr in part:
        st = collections.Counter()
        for row, (_, before), after in zip(rr, ref[offset:], got[offset:]):
            gold = row[2]
            a, b = right(gold, before), right(gold, after)
            st.update(n=1, prev=a, now=b, up=b and not a, down=a and not b, changed=before != after,
                      exact_prev=before in gold.split(' || '), exact=after in gold.split(' || '))
            if suite in ('h6dev', 'h6test', 'h6short', 'h6sample', 'contrast', 'independent', 'senses136', 'senses138') and len(row) >= 4 and row[3]:
                mark = row[3]
                st.update(annotated=1, mark_prev=mark in before, mark=mark in after)
            if before != after and suite in ('h6dev', 'examples'):
                changes.append('\t'.join(['+' if b and not a else '-' if a and not b else '~', k, row[1], gold, before, after]))
        offset += len(rr)
        all_stats.update(st)
        print(f'  {k or "1"} {st["prev"]}->{st["now"]}/{st["n"]} +{st["up"]} -{st["down"]} different={st["changed"]}')
    if changes:
        (dst / (suite + '.diff')).write_text('\n'.join(changes) + '\n', encoding='utf8')
    print(dict(all_stats), f'{100*all_stats["prev"]/len(rows):.3f}% -> {100*all_stats["now"]/len(rows):.3f}%', flush=True)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('exe', type=Path)
    p.add_argument('tag')
    p.add_argument('--dict', type=Path, default=ROOT / 'dict')
    p.add_argument('--work', type=Path, default=ROOT / 'build/lab')
    p.add_argument('--ms', type=int, choices=(0, 1), default=0)
    p.add_argument('--suite', default='dev,h6dev')
    p.add_argument('--base')
    p.add_argument('--tune', default='')
    p.add_argument('--jobs', type=int, default=4)
    p.add_argument('--ranks', action='store_true')
    opt = p.parse_args()
    opt.exe = opt.exe.resolve()
    if opt.ms:
        opt.jobs = 1
    t0 = time.perf_counter()
    for suite in opt.suite.split(','):
        evaluate(opt, suite)
    print('elapsed', round(time.perf_counter() - t0, 1), 's')
