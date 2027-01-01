"""Write paired, aggregate-only conversion scores from compare.py outputs."""
import argparse
import hashlib
import json
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from compare import ROOT, SIM, SETS, get_rows, right


def simulated(path, rows):
    lines = path.read_text(encoding='utf8').splitlines()
    if len(lines) != len(rows):
        raise ValueError(f'{path} contains {len(lines)} lines for {len(rows)} inputs')
    for i, (line, row) in enumerate(zip(lines, rows), 1):
        reading, sep, text = line.partition('\t')
        if not sep or reading != row[1]:
            raise ValueError(f'input mismatch at {path} line {i}')
        yield text


def score(items):
    n = len(items)
    if not n:
        raise ValueError('empty test set')
    total = dict(n=n, old=0, new=0, improved=0, regressed=0, changed=0,
                 exact_old=0, exact_new=0)
    for (_, _, gold, *_), a, b in items:
        old, new = right(gold, a), right(gold, b)
        total['old'] += old
        total['new'] += new
        total['improved'] += new and not old
        total['regressed'] += old and not new
        total['changed'] += a != b
        total['exact_old'] += a in gold.split(' || ')
        total['exact_new'] += b in gold.split(' || ')
    return total


def legacy_answers():
    return {answer for f in SIM.glob('input*.tsv')
            for line in f.read_text(encoding='utf-8-sig').splitlines()
            if len(cols := line.split('\t')) >= 3 for answer in cols[2].split(' || ')}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('base')
    p.add_argument('tag')
    p.add_argument('--ms', type=int, choices=(0, 1), default=0)
    p.add_argument('--work', type=Path, default=ROOT / 'build/lab')
    p.add_argument('--suite', default='test,h6test,contrast,independent,examples')
    p.add_argument('--out', type=Path)
    args = p.parse_args()
    report = {'ms_ime': bool(args.ms), 'suites': {}}
    for suite in args.suite.split(','):
        rows = [row for k in SETS[suite] for row in get_rows(k, args.work)]
        old, new = (list(simulated(args.work / f'{t}{args.ms}' / (suite+'.txt'), rows))
                    for t in (args.base, args.tag))
        values = list(zip(rows, old, new))
        result = score(values)
        result['input_sha256'] = hashlib.sha256(
            ''.join('\t'.join(row) + '\n' for row in rows).encode('utf8')).hexdigest()
        for key, tag, answers in [('old', args.base, old), ('new', args.tag, new)]:
            meta = args.work / f'{tag}{args.ms}' / (suite + '.meta.json')
            if not meta.exists():
                continue
            m = json.loads(meta.read_text(encoding='utf8'))
            digest = hashlib.sha256(''.join(t + '\n' for t in answers).encode('utf8')).hexdigest()
            if (m['n'] != len(rows) or m['input_sha256'] != result['input_sha256'] or
                    m['answer_sha256'] != digest):
                raise ValueError(f'stale metadata in {meta}')
            result.setdefault('kana_mismatches', {})[key] = m['kana_mismatches']
            if 'exact_with_one_change' in m:
                counts = m['exact_with_one_change']
                seq = [counts[str(i)] for i in (1, 2, 3, 5, 9)]
                if seq[0] != result['exact_' + key] or seq[-1] > len(rows) or sorted(seq) != seq:
                    raise ValueError(f'inconsistent candidate counts in {meta}')
                result.setdefault('exact_with_one_change', {})[key] = counts
        if suite == 'h6test':
            prior = legacy_answers()
            result['excluding_sim_gold'] = score([item for item in values
                if prior.isdisjoint(item[0][2].split(' || '))])
        if suite in ('shortblind', 'shortchallenge', 'blind136'):
            result['by_length'] = {f'{a}-{b}': score([v for v in values if a <= len(v[0][1]) <= b])
                                   for a, b in ((3, 6), (7, 10), (11, 14))}
            result['by_category'] = {label: score([v for v in values if v[0][3] == label])
                                     for label in sorted({r[3] for r in rows})}
        if suite in ('test','h6test','short137','long137','h6sample','short138','long138','senses138'):
            spans = ((2,6),(7,9),(10,12),(13,19),(20,29),(30,39),(40,10000))
            result['by_length'] = {}
            for lo,hi in spans:
                part = [v for v in values if lo <= len(v[0][1]) <= hi]
                if part:
                    result['by_length'][f'{lo}-{hi}' if hi<10000 else '40+'] = score(part)
            for key,lo,hi in (('up_to_12',1,12),('over_12',13,10000),('at_least_20',20,10000)):
                part = [v for v in values if lo<=len(v[0][1])<=hi]
                if part: result[key]=score(part)
        if suite in ('short137','long137','chatdev137','suffixdev137','short138','long138'):
            if any(len(r)!=4 or not r[3] for r in rows):
                raise ValueError(f'{suite}: missing category')
            result['by_category'] = {label: score([v for v in values if v[0][3] == label])
                                     for label in sorted({r[3] for r in rows})}
            if suite in ('short137','long137'):
                result['by_level'] = {level: score([v for v in values if v[0][3].split('_')[0]==level])
                                      for level in sorted({r[3].split('_')[0] for r in rows})}
        if suite in ('blind136','short137','long137','short138','long138'):
            for tag, flag in [('kana_ok', True), ('requires_change', False)]:
                group = [v for v in values if right(v[0][2], v[0][1]) == flag]
                if group: result[tag] = score(group)
        if suite in ('senses136','senses138'):
            if len(rows) % 2 or any(len(r) != 4 or not r[3] for r in rows):
                raise ValueError('expected adjacent pairs with a target spelling')
            pairs = list(zip(values[::2], values[1::2]))
            if any(x[0][3] == y[0][3] for x, y in pairs):
                raise ValueError('each pair must contrast two spellings')
            for name, test in [('target', lambda r, out: r[3] in out),
                               ('sentence', lambda r, out: right(r[2], out))]:
                outcomes = [[all(test(v[0], v[col]) for v in pair) for col in (1, 2)]
                            for pair in pairs]
                result['paired_'+name] = dict(n=len(pairs), old=sum(a for a,b in outcomes),
                    new=sum(b for a,b in outcomes), improved=sum(b and not a for a,b in outcomes),
                    regressed=sum(a and not b for a,b in outcomes))
            result['target'] = dict(n=len(values), old=sum(r[3] in a for r,a,b in values),
                                    new=sum(r[3] in b for r,a,b in values))
        report['suites'][suite] = result
    if 'shortblind' in report['suites'] and 'shortchallenge' in report['suites']:
        first, second = (report['suites'][s] for s in ('shortblind', 'shortchallenge'))
        assert {r[1] for r in get_rows('shortblind', args.work)}.isdisjoint(
            r[1] for r in get_rows('shortchallenge', args.work))
        report['combined_short'] = {k: first[k] + second[k] for k in first if isinstance(first[k], int)}
        report['through_six_kana'] = {k: v + second['by_length']['3-6'][k]
                                      for k, v in first['by_length']['3-6'].items()}
    text = json.dumps(report, ensure_ascii=False, indent=2)
    if args.out:
        args.out.parent.mkdir(exist_ok=True, parents=True)
        args.out.write_text(text + '\n', encoding='utf8', newline='\n')
    else:
        print(text)


if __name__ == '__main__':
    main()
