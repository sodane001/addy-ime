"""Check the published v1.3.8 measurements without running the IME or training."""
from functools import cache
import hashlib
import json
from pathlib import Path
import re
import statistics


HERE = Path(__file__).resolve().parent
RESULTS = HERE / 'results'
COLUMNS = ('old', 'new', 'n', 'improved', 'regressed', 'changed', 'exact_old', 'exact_new')
VERSIONS = ('1.3.7', '1.3.8')


@cache
def read(name):
    return json.loads((RESULTS / (name + '.json')).read_text(encoding='utf-8-sig'))


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def check(condition, message):
    if not condition:
        raise ValueError(message)


def paired(row, label, previous='old', current='new'):
    n, a, b = row['n'], row[previous], row[current]
    gains, losses = row['improved'], row['regressed']
    check(0 <= gains <= b <= n and 0 <= losses <= a <= n, label + ' score range')
    check(b - a == gains - losses, label + ' net change')
    check(gains + losses <= row['changed'] <= n, label + ' changed answers')
    check(a + gains <= n, label + ' union of correct answers')


def walk(obj, label):
    """Visit the group totals and the disaggregated scores in each file."""
    if not isinstance(obj, dict):
        return 0
    count = 0
    if {'old', 'new', 'n', 'improved', 'regressed', 'changed'} <= obj.keys():
        paired(obj, label)
        for k in ('old', 'new'):
            check(0 <= obj['exact_' + k] <= obj[k], label + ' exact ' + k)
        for section in ('by_length', 'by_level', 'by_category'):
            if section in obj:
                for k in COLUMNS:
                    check(obj[k] == sum(d[k] for d in obj[section].values()), f'{label} {section} {k}')
        count = 1
    return count + sum(walk(v, label + '.' + k) for k, v in obj.items())


def check_scores():
    ref = read('ms0')['suites']
    groups = 0
    for name, ms, n in [('ms0', False, 27), ('ms1', True, 12), ('rank138_effect', False, 9)]:
        data = read(name)
        check(data['ms_ime'] == ms and len(data['suites']) == n, name + ' configuration')
        groups += walk(data, name)
        for key, row in data['suites'].items():
            label = name + ' ' + key
            for field in ('input_sha256', 'n'):
                check(row[field] == ref[key][field], label + ' ' + field)
            check(row['kana_mismatches'] == {'old': 0, 'new': 0}, label + ' kana')
            for k in ('old', 'new'):
                ranks = [row['exact_with_one_change'][k][i] for i in ('1', '2', '3', '5', '9')]
                check(ranks == sorted(ranks) and ranks[0] == row['exact_' + k] and ranks[-1] <= row['n'],
                      label + ' candidate ranks')
            if name == 'rank138_effect':
                for field in ('new', 'exact_new'):
                    check(row[field] == ref[key][field], label + ' deployed model')
                check(row['exact_with_one_change']['new'] == ref[key]['exact_with_one_change']['new'],
                      label + ' deployed candidates')
    print(f'PASS 48 comparisons, {groups} score groups')


def check_blind():
    inputs = json.loads((HERE / 'overlap_blind138.json').read_text(encoding='utf-8-sig'))['inputs']
    for name, expected in inputs.items():
        check(digest(HERE / (name + '.tsv')) == expected == read('ms0')['suites'][name]['input_sha256'],
              name + ' locked input')
    pattern = re.compile(r'^(FULL|DISJOINT) (.+?): (\d+)->(\d+)/(\d+) .*?'
                         r'\+(\d+) -(\d+) changed=(\d+) exact=(\d+)->(\d+)/(\d+)', re.M)
    for mode in ('0', '1'):
        groups = {}
        text = (RESULTS / f'blind{mode}.txt').read_text(encoding='utf-8-sig')
        for match in pattern.finditer(text):
            subset, name, *values = match.groups()
            row = dict(zip(COLUMNS, map(int, values[:-1]), strict=True))
            paired(row, subset + ' ' + name)
            check((subset, name) not in groups and row['n'] == int(values[-1]), name + ' duplicate or size')
            groups[subset, name] = row
            if subset == 'FULL' and name != 'all rows':
                ref = read('ms' + mode)['suites'][name]
                check(all(row[k] == ref[k] for k in COLUMNS), name + ' full set')
        check(len(groups) == 8, 'locked subsets')
        for subset in ('FULL', 'DISJOINT'):
            for k in COLUMNS:
                check(groups[subset, 'all rows'][k] == sum(groups[subset, name][k] for name in inputs),
                      subset + ' ' + k)
        check(groups['FULL', 'all rows']['n'] == 3431 and groups['DISJOINT', 'all rows']['n'] == 3299,
              'overlap exclusions')
    print('PASS locked inputs and scores with and without overlaps')


def check_contexts():
    main = read('ms0')['suites']
    ctx = read('contexts138')
    check(ctx['input_sha256'] == main['h6test']['input_sha256'], 'homophone inputs')
    walk(ctx, 'contexts')
    for mode in (0, 1):
        data = ctx['runs'][str(mode)]
        for split in ('reading', 'window'):
            for k in ('n', 'old', 'new', 'improved', 'regressed', 'changed'):
                check(data['marked'][k] == data['seen_' + split][k] + data['other_' + split][k],
                      f'contexts {mode} {split} {k}')
        public = read('external_ms1' if mode else 'external')
        check(public['ms'] == mode and public['sources'] == read('external')['sources'], 'public inputs')
        for suite, row in public['scores'].items():
            paired(row, suite, 'prev', 'now')
    for name in ('test', 'h6test'):
        for kind in ('left', 'cut', 'surface'):
            label = kind + '_' + name
            data = read(label)
            check((data['cut'], data['surface_only']) == (kind == 'cut', kind == 'surface'), label)
            if kind == 'cut':
                check(data['input_sha256'] == read('left_' + name)['input_sha256'], label + ' input')
            row = data['scores']
            paired(row, label, 'old1', 'new1')
            for ver in ('old', 'new'):
                ranks = [row[ver + k] for k in '1359']
                check(ranks == sorted(ranks) and ranks[-1] <= row['n'], label + ' ranking')
    seq, commits = read('sequence138'), read('commits138')
    walk(seq, 'sequence')
    walk(commits, 'commits')
    third = seq['runs']['3']
    check(third['input_sha256'] == commits['input_sha256'], 'three-part input')
    for name, n in seq['source_rows'].items():
        check(n == main[name]['n'], name + ' before splitting')
        for k in ('n', 'old', 'new', 'exact_old', 'exact_new'):
            check(third['suites'][name][k] == commits['space'][name][k], f'continued input {name} {k}')
    print('PASS context, public data and three-part conversions')


def check_keys():
    live = read('live138')
    for suffix, mode in (('', 0), ('_ms1', 1), ('_server', 0)):
        keys = read('dispatch138' + suffix)
        check(keys['ms'] == mode and (keys['old'], keys['current']) == VERSIONS, 'key replay mode')
        ref = read('dispatch138_ms1') if suffix else live
        check(keys['input_sha256'] == ref['input_sha256'], suffix + ' key replay input')
        if suffix == '_server':
            check(keys['private_server_identical'] is True, 'server replay')
        check(keys['base'].keys() == keys['final'].keys(), 'key replay suites')
        for name in keys['base']:
            for k in ('n', 'pause_reading_n', 'keys_per_pass', 'space_after_preview_sample'):
                check(keys['base'][name][k] == keys['final'][name][k], f'{name} {k}')
            for side, version in (('base', 'old'), ('final', 'new')):
                row = keys[side][name]
                label = f'keys{suffix} {name} {side}'
                check(row['immediate_diff_from_sim'] == row['immediate_commit_reading_mismatch'] == 0,
                      label + ' immediate conversion')
                if name != 'terminal_n':
                    src = read('ms' + str(mode))['suites'][name]
                    check((row['n'], row['immediate_correct']) == (src['n'], src[version]), label + ' scores')
                if not suffix:
                    observed = live['suites'][name]
                    check(row['preview_correct'] == observed['preview_' + version] and
                          row['immediate_correct'] == observed['space_' + version], label + ' preview')
                if version == 'new':
                    check(row['preview_commit_reading_mismatch'] == row['after_space_commit_reading_mismatch']
                          == row['preview_changed_on_enter'] == 0, label + ' commit')
                check(0 <= row['cycled_first_clause'] <= row['space_after_preview_sample'] <= row['n'],
                      label + ' cycling')
    soak = read('soak')
    for key in ('native', 'x86', 'scalar'):
        row = soak['builds'][key]
        check(row['conversions'] == row['passes'] * soak['rows'], key + ' conversions')
        check(row['top_changes'] == row['path_or_segment_changes'] == row['alternatives_or_rank_changes'] == 0,
              key + ' changes')
    print('PASS key replay, server equivalence and repeated conversions')


def check_timing():
    for name in ('short137', 'long137', 'input24', 'ms1_short137', 'ms1_long137'):
        data = read('timing_' + name)
        source = (HERE.parent / 'sim' if name == 'input24' else HERE) / (name.removeprefix('ms1_') + '.tsv')
        check(data['input'] == source.name and data['sha256'] == digest(source), name + ' timing input')
        check(data['ms_ime'] == name.startswith('ms1_') and data['cycles'] == 2, name + ' timing mode')
        check(data['n'] == sum(bool(s) for s in source.read_text(encoding='utf-8-sig').splitlines()), name)
        check([r['version'] for r in data['runs']] == [VERSIONS[i] for i in (0, 1, 1, 0) * 2], name + ' order')
        for version in VERSIONS:
            runs = [row['ms'] for row in data['runs'] if row['version'] == version]
            check(all(0 < r['p50'] <= r['p95'] <= r['p99'] and r['mean'] > 0 for r in runs), name + ' time')
            for k in ('mean', 'p50', 'p95', 'p99'):
                expected = statistics.median(row[k] for row in runs)
                check(round(expected, 6) == data['median_ms'][version][k], f'{name} {version} {k}')
    print('PASS timings for all five input sets')


if __name__ == '__main__':
    check_scores()
    check_blind()
    check_contexts()
    check_keys()
    check_timing()
