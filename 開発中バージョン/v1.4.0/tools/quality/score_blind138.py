"""Count input overlaps, then optionally score paired compare.py outputs.

Input-only by default. Use --before and --after together to read output files.
No individual inputs, reference spellings, or predictions are printed.
"""
import argparse
from collections import Counter, defaultdict
from functools import lru_cache
import hashlib
import json
from pathlib import Path
import re
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from check_blind138 import FILES, FROZEN, ROOT, file_rows, key, norm, sample_rows

SCHEMA = 'addy138-mask-1'
SENSES = 'senses138'
BASE_DERIVED = set('auxiliaries chat collision gramold numfull paircases pairdev pairomit polite presence spoken'.split())
BASE_DEV = set('adj counterex grammarcases guards idiom misc numguard omit smoke travel'.split())
DERIVED = BASE_DERIVED | {'dialog', 'dialogextra', 'requests', 'paircases2'}
DEV = BASE_DEV | {'honors'}
MAIN = ('choices', 'left', 'extra')
TYPES = ('reading', 'spelling', 'cross')


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def sources(opt):
    # Keep complete training sentences, committed fragments, and independently
    # authored development inputs separate even when the files share examples.
    if opt.main:
        for name in MAIN:
            yield name, opt.main / name / 'data.json'
    if opt.grammar:
        files = sorted(p for p in opt.grammar.glob('*.tsv') if p.stem != 'counts')
        missing = (BASE_DERIVED | BASE_DEV) - {p.stem for p in files}
        if missing:
            raise ValueError('Missing grammar inputs: ' + ', '.join(sorted(missing)))
        for p in files:
            if p.stem in DERIVED:
                yield 'derived', p
            elif p.stem in DEV:
                yield 'grammar', p
            else:
                # The grammar lab stores input cases as TSV. Its one word
                # frequency table, counts.tsv, is excluded above.
                print(f'Additional grammar input {p.name} counted as other', file=sys.stderr)
                yield 'other', p
    for path in opt.dev or []:
        yield 'dev', path


def empty_masks():
    # Integer bitsets use the least significant bit for TSV row one.
    return {suite: dict.fromkeys(TYPES, 0) for suite in FILES}


def combined(masks, suite):
    m = masks[suite]
    return m['reading'] | m['spelling'] | m['cross']


def merge(parts):
    result = empty_masks()
    for part in parts:
        for suite in FILES:
            for k in TYPES:
                result[suite][k] |= part[suite][k]
    return result


def build_manifest(paths, datasets):
    # Index every accepted spelling, including the unconverted reading when
    # explicitly acceptable. Compare both columns in both directions.
    store = defaultdict(list)
    for suite, rows in datasets.items():
        for i, (_, kana, answers, _) in enumerate(rows):
            store[key(kana)].append((suite, i, 'reading'))
            for item in set(map(key, answers)):
                store[item].append((suite, i, 'spelling'))

    normalize = lru_cache(maxsize=80000)(key)
    result = []
    for group, path in paths:
        checksum = digest(path)
        masks = empty_masks()

        def add(value, kind):
            for suite, index, expected in store.get(normalize(value), ()):
                mode = kind if kind == expected else 'cross'
                masks[suite][mode] |= 1 << index

        n = 0
        for kana, answers in sample_rows(path):
            n += 1
            add(kana, 'reading')
            for answer in answers:
                add(answer, 'spelling')
        if n == 0 or digest(path) != checksum:
            raise ValueError(f'{path.name} is empty or changed while being checked')
        encoded = {s: {k: hex(v) for k, v in m.items()} for s, m in masks.items()}
        result.append(dict(group=group, file=path.parent.name + '/' + path.name,
                           count=n, sha256=checksum, masks=encoded))
    if not result:
        raise ValueError('Supply --main, --grammar, --dev or a saved --mask')
    return dict(schema=SCHEMA, inputs=FROZEN,
                score_sha256=digest(ROOT / 'tools/sim/score.py'), sources=result)


def unpack(manifest, datasets):
    if manifest['schema'] != SCHEMA or manifest['inputs'] != FROZEN:
        raise ValueError('Wrong mask schema or evaluation hashes')
    if manifest['score_sha256'] != digest(ROOT / 'tools/sim/score.py'):
        raise ValueError('Different score.py from the saved mask')
    if not manifest['sources']:
        raise ValueError('Mask has no source files')
    for source in manifest['sources']:
        if source['count'] < 1 or not re.fullmatch('[a-f0-9]{64}', source['sha256']):
            raise ValueError('Invalid input metadata')
        masks = empty_masks()
        for suite, rows in datasets.items():
            for k in TYPES:
                value = int(source['masks'][suite][k], 16)
                if value < 0 or value.bit_length() > len(rows):
                    raise ValueError('Out-of-range overlap mask')
                masks[suite][k] = value
        yield source['group'], source['file'], source['count'], masks


def print_overlap(label, count, masks):
    y = s = both = cross_only = 0
    for m in masks.values():
        y += (m['reading'] & ~m['spelling']).bit_count()
        s += (m['spelling'] & ~m['reading']).bit_count()
        both += (m['spelling'] & m['reading']).bit_count()
        cross_only += (m['cross'] & ~(m['reading'] | m['spelling'])).bit_count()
    counts = [combined(masks, suite).bit_count() for suite in FILES]
    assert sum(counts) == y + s + both + cross_only
    print(label, count, y, s, both, cross_only, sum(counts), *counts, sep='\t')


def exclusions(datasets, manifest):
    totals = Counter()
    groups = defaultdict(list)
    # Four disjoint bins. Count a cross-column match only when neither
    # reading nor spelling matches its own column in this source group.
    print('source\tinput_rows\tyomi_only\tspelling_only\tboth\tcross_only\tunion\tshort\tlong\tsenses')
    for group, path, n, masks in unpack(manifest, datasets):
        totals[group] += n
        groups[group].append(masks)
        print_overlap(path, n, masks)
    merged = {group: merge(parts) for group, parts in groups.items()}
    for group, masks in merged.items():
        print_overlap('group/' + group, totals[group], masks)
    all_masks = merge(merged.values())
    print_overlap('ALL', sum(totals.values()), all_masks)

    intersections = Counter()
    excluded = {}
    for suite, rows in datasets.items():
        hits = combined(all_masks, suite)
        for i in range(len(rows)):
            if (hits >> i) & 1:
                membership = tuple(g for g, m in merged.items() if (combined(m, suite) >> i) & 1)
                intersections[suite, '+'.join(membership)] += 1
        # Keep the homophone contrast intact. Drop the partner even if
        # its own sentence did not collide with the additional inputs.
        remove = hits
        if suite == SENSES:
            assert len(rows) % 2 == 0
            for i in range(0, len(rows), 2):
                if hits & (3 << i):
                    remove |= 3 << i
        excluded[suite] = remove
        n, direct, dropped = len(rows), hits.bit_count(), remove.bit_count()
        print(f'{suite}: total={n} direct={direct} mates={dropped-direct} remaining={n-dropped}')
    total = sum(map(len, datasets.values()))
    lost = sum(v.bit_count() for v in excluded.values())
    print(f'All suites: total={total} excluded={lost} remaining={total-lost}')
    for (suite, combination), n in sorted(intersections.items()):
        print('Exact group membership', suite, combination, n, sep='\t')
    return excluded


def read_predictions(folder, suite, rows):
    path = folder / (suite + '.txt')
    lines = path.read_text(encoding='utf-8-sig').splitlines()
    if len(rows) != len(lines):
        raise ValueError(f'{path.name}: expected {len(rows)} lines, received {len(lines)}')
    outputs = []
    for i, (line, row) in enumerate(zip(lines, rows, strict=True), 1):
        cols = line.split('\t')
        if len(cols) != 2 or cols[0] != row[1]:
            raise ValueError(f'{path.name}: reading/order mismatch at line {i}')
        outputs.append(cols[1])
    return outputs


def row_scores(row, old, new):
    # Use the unchanged whole-sentence score.norm, not the more permissive
    # overlap key. The marker is a separate literal substring diagnostic.
    _, _, answers, _ = row
    accepted = set(map(norm, answers))
    a, b = norm(old) in accepted, norm(new) in accepted
    return Counter(n=1, old=a, new=b, up=b and not a, down=a and not b,
                   changed=old != new, exact_old=old in answers, exact_new=new in answers)


def show_score(title, st):
    n = st['n']
    if not n:
        print(title, 'no remaining rows')
        return
    a, b = st['old'], st['new']
    assert b - a == st['up'] - st['down']
    print(f"{title}: {a}->{b}/{n} ({100*a/n:.3f}% -> {100*b/n:.3f}%, {100*(b-a)/n:+.3f} pp)"
          f" +{st['up']} -{st['down']} changed={st['changed']}"
          f" exact={st['exact_old']}->{st['exact_new']}/{n}")
    if 'pairs' in st:
        print(f"  marks={st['mark_old']}->{st['mark_new']}/{n}"
              f" both_sentences={st['pair_old']}->{st['pair_new']}/{st['pairs']}"
              f" both_marks={st['both_old']}->{st['both_new']}/{st['pairs']}")


def evaluate(suite, rows, old, new, skip):
    st = Counter()
    for i, (row, a, b) in enumerate(zip(rows, old, new, strict=True)):
        if (skip >> i) & 1:
            continue
        result = row_scores(row, a, b)
        st.update(result)
        if suite == SENSES:
            ma, mb = row[3] in a, row[3] in b
            st.update(mark_old=ma, mark_new=mb)
            if i % 2 == 0:
                assert ((skip >> (i + 1)) & 1) == 0
                previous = result['old'], result['new'], ma, mb
            else:
                assert ((skip >> (i - 1)) & 1) == 0
                st.update(pairs=1, pair_old=previous[0] and result['old'],
                          pair_new=previous[1] and result['new'],
                          both_old=previous[2] and ma, both_new=previous[3] and mb)
    return st


def score(datasets, excluded, before, after):
    versions = {
        suite: (read_predictions(before, suite, rows), read_predictions(after, suite, rows))
        for suite, rows in datasets.items()
    }
    for label, masked in [('FULL', False), ('DISJOINT', True)]:
        total = Counter()
        for suite, rows in datasets.items():
            old, new = versions[suite]
            result = evaluate(suite, rows, old, new, excluded[suite] if masked else 0)
            show_score(label + ' ' + suite, result)
            for k in ('n', 'old', 'new', 'up', 'down', 'changed', 'exact_old', 'exact_new'):
                total[k] += result[k]
        show_score(label + ' all rows', total)


def main():
    if not __debug__:
        raise RuntimeError('Run without -O. Assertion checks must remain enabled.')
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--main', type=Path, help='Root containing choices, left and extra data.json files')
    parser.add_argument('--grammar', type=Path, help='Grammar lab input TSV folder (excludes counts.tsv)')
    parser.add_argument('--dev', type=Path, nargs='+', help='Additional input TSVs or training JSON')
    parser.add_argument('--save-mask', type=Path, help='Write overlap bitsets and input metadata to JSON')
    parser.add_argument('--mask', type=Path, help='Read a saved mask instead of scanning source inputs')
    parser.add_argument('--before', type=Path, help='compare.py output directory for v1.3.7')
    parser.add_argument('--after', type=Path, help='compare.py output directory for v1.3.8')
    opt = parser.parse_args()
    if bool(opt.before) != bool(opt.after):
        parser.error('Supply --before and --after together')
    if opt.mask and any((opt.main, opt.grammar, opt.dev, opt.save_mask)):
        parser.error('Use --mask alone or provide input paths and optionally --save-mask')
    if not any((opt.main, opt.grammar, opt.dev, opt.mask)):
        parser.error('Supply --main, --grammar, --dev or --mask')
    datasets = {name: file_rows(HERE / f'{name}.tsv') for name in FILES}
    if opt.mask:
        print('Mask SHA-256', digest(opt.mask))
        manifest = json.loads(opt.mask.read_text(encoding='utf-8'))
    else:
        paths = list(sources(opt))
        manifest = build_manifest(paths, datasets)
    excluded = exclusions(datasets, manifest)
    if opt.save_mask:
        if opt.save_mask.suffix != '.json' or opt.save_mask.resolve() in {p.resolve() for _, p in paths}:
            parser.error('--save-mask must name a separate JSON file')
        text = json.dumps(manifest, ensure_ascii=False, sort_keys=True, indent=2)
        opt.save_mask.write_text(text + '\n', encoding='utf-8', newline='\n')
        print('Mask SHA-256', digest(opt.save_mask))
    if opt.before:
        score(datasets, excluded, opt.before, opt.after)


if __name__ == '__main__':
    main()
