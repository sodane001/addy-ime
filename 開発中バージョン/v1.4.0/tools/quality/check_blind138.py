"""Validate independent input sets without running any conversion engine.

The default reference tree is the unmodified sibling v1.3.7 folder. Optionally
also check the recovered training readings produced by usage_v134/prepare.py.
"""
from collections import Counter, defaultdict
from functools import lru_cache
from pathlib import Path
import argparse
import hashlib
import json
import re
import statistics
import struct
import sys
import unicodedata
import zipfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
PREV = ROOT.parent / 'v1.3.7'
sys.path[:0] = [str(ROOT / 'tools/sim'), str(ROOT / 'tools/input')]
from kana2romaji import T, conv
from makeforms import rows as forms
from score import norm

FILES = ('short138', 'long138', 'senses138')
# Fixed before any conversion outputs for these evaluation inputs were reviewed.
FROZEN = {
    'short138': '1ec13207193be62327d642e4fcf12112ed38cd9a7d38b0d6d0eacff875458d66',
    'long138': '99d31f75e9abde8777491867f1ccfced6784cb183fb6bca7243208bc840154d3',
    'senses138': '74cff6cff203b46ceae78db4f66e010b774caca3be2a1417542be596c940631e',
}
# Counts include duplicate source rows and alternative spellings.
REFERENCE_SIZES = {
    'evaluation': 623588, 'examples': 1761430, 'source drafts': 1102832,
    'collocations': 737988, 'registered': 938356, 'recovered': 2659764,
}
KANA = re.compile('[ぁ-ゖー、。！？]+')
KANJI = re.compile('[一-鿿々]')
PUNCT = re.compile(r'[\s、。，,.!?・「」『』【】()…〜~：:;"“”‘’]+')
COLLOC = re.compile(r'^\{ L"([^"]*)", L"([^"]*)", L"([^"]*)", L"([^"]*)", L"([^"]*)",')
PARTICLES = '-/を/が/に/で/は/も/の/と/へ/から/まで/より/や'
KATA = str.maketrans({c+96: c for c in range(ord('ぁ'), ord('ゖ')+1)})
DIGITS = str.maketrans('123456789', '一二三四五六七八九')


def key(text):
    """Ignore spacing, punctuation, glyph width and the official scoring variants."""
    return norm(PUNCT.sub('', unicodedata.normalize('NFKC', text)))


def evaluations(src):
    tools = src / 'tools'
    paths = sorted((tools / 'sim').glob('*.tsv'))
    paths += [tools / 'quality' / f'{f}.tsv' for f in (
        'blind136', 'chatdev137', 'contrast', 'examples', 'examples135',
        'examples136', 'independent', 'long137', 'neutral137', 'senses136',
        'short137', 'shortblind', 'shortchallenge', 'suffixdev137')]
    paths += sorted((tools / 'regress').glob('in_*.tsv'))
    paths += sorted((tools / 'clause/words').glob('*.tsv'))
    paths += sorted((tools / 'input').glob('scenarios*.tsv'))
    for path in paths:
        with path.open(encoding='utf-8-sig') as f:
            for line in f:
                if line.startswith('#') or not line.strip():
                    continue
                cols = line.rstrip('\n').split('\t')
                if path.name.startswith('scenarios'):
                    values = cols[1:5]
                elif re.fullmatch('[ -~]+', cols[0]) and len(cols) >= 3:
                    values = cols[1:3]
                else:
                    values = cols[:2]
                for v in values:
                    yield from v.split(' || ')
                if path.name == 'netnames.tsv':
                    # Additional input frames from tools/clause/words.py.
                    yield f'きのう{cols[0]}のどうがをみた'
                    yield f'さいきん{cols[0]}がにんきだ'
                    yield f'ともだちと{cols[0]}のはなしをした'
    for _, kana, surface in forms():
        yield kana
        yield surface


def examples(src):
    root = src / 'dict/src'
    for version in ('1210', '1211'):
        for path in sorted((root / f'usage_v{version}/text').glob('*.txt')):
            with path.open(encoding='utf-8-sig') as f:
                for row in f:
                    if row.strip() and not row.startswith('#'):
                        yield row.strip()
    for path in sorted((root / 'usage_v131/ph').glob('*.tsv')):
        with path.open(encoding='utf-8-sig') as f:
            for row in f:
                cols = row.strip().split('\t')
                if len(cols) >= 3:
                    yield from cols[2].split('、')
    for version in ('132', '133'):
        path = root / f'usage_v{version}/text/usage_text_v{version}.zip'
        with zipfile.ZipFile(path) as z:
            for name in sorted(z.namelist()):
                if name.endswith('.txt'):
                    for row in z.read(name).decode('utf-8-sig').splitlines():
                        if row.strip() and not row.startswith('#'):
                            yield row.strip()


def source_drafts(src):
    """Old example text before compilation. Remove optional reading tags."""
    root = src / 'dict/src'
    marks = re.compile(r'\[([^\[\]|]+)\|[^\[\]]+\]')
    def sentences(rows):
        for line in rows:
            line = line.strip()
            if line and not line.startswith('#'):
                yield marks.sub(r'\1', line)
    for path in sorted((root / 'usage_v131/tm').glob('*.txt')):
        with path.open(encoding='utf-8-sig') as f:
            yield from sentences(f)
    for version in ('132', '133'):
        for path in sorted((root / f'usage_v{version}/text').glob('*.zip')):
            if path.name == f'usage_text_v{version}.zip':
                continue
            with zipfile.ZipFile(path) as z:
                for name in sorted(z.namelist()):
                    if name.endswith('.txt'):
                        yield from sentences(z.read(name).decode('utf-8-sig').splitlines())


def collocations(src):
    for name in ('CollocationData.inc', 'CollocationLemmaData.inc'):
        with (src / 'src/ime_core' / name).open(encoding='utf-8-sig') as f:
            for line in f:
                m = COLLOC.match(line)
                if not m:
                    continue
                r1, s1, r2, s2, spec = m.groups()
                for particle in (spec or PARTICLES).split('/'):
                    if particle == '*':
                        continue
                    p = '' if particle == '-' else particle
                    yield r1 + p + r2
                    yield s1 + p + s2


def registered(src):
    for version in ('135', '136', '137'):
        for path in sorted((src / f'dict/src/usage_v{version}').glob('*.tsv')):
            with path.open(encoding='utf-8-sig') as f:
                for row in f:
                    if row.strip() and not row.startswith('#'):
                        yield from row.strip().split('\t')
    data = (src / 'dict/addy_short.bin').read_bytes()
    magic, version, count = struct.unpack_from('<4sII', data)
    assert (magic, version) == (b'ADSP', 1)
    blob = 24 + 8*count
    for offset, n, m, _, _ in struct.iter_unpack('<IBBBB', data[24:blob]):
        a = blob + 2*offset
        b = a + 2*n
        yield data[a:b].decode('utf-16le')
        yield data[b:b+2*m].decode('utf-16le')


def derived(training, name):
    with (training / name).open(encoding='utf-8-sig') as f:
        for line in f:
            if name == 'tagged.tsv':
                word, left, right = line.rstrip('\n').split('\t')
                yield left + word + right
            else:
                yield line.split('\t', 1)[0]


def recovered(training):
    # Verify all four training files without rescanning repeated texts.
    # Both derived files preserve the order of examples in reads.tsv.
    tagged, tokens = derived(training, 'tagged.tsv'), derived(training, 'tokens.tsv')
    a, b = next(tagged, None), next(tokens, None)
    n = na = nb = missing = 0
    with ((training / 'reads.tsv').open(encoding='utf-8-sig') as f,
          (training / 'plain.txt').open(encoding='utf-8-sig') as plain):
        for row, original in zip(f, plain, strict=True):
            text, reading, *_ = row.rstrip('\n').split('\t')
            assert text == original.rstrip('\n')
            while a == text:
                na += 1
                a = next(tagged, None)
            while b == text:
                nb += 1
                b = next(tokens, None)
            n += 1
            yield text
            if reading:
                yield reading
            else:
                missing += 1
    assert a is None and b is None
    assert (n, na, nb, missing) == (1292095, 276822, 1012551, 2824)
    print('Training', n, 'texts,', na, 'tagged,', nb, 'tokenized,', missing, 'without full reading')
    for name in ('h6dev.tsv', 'h6test.tsv'):
        with (training.parent / name).open(encoding='utf-8-sig') as f:
            for row in f:
                _, reading, surface, *_ = row.rstrip('\n').split('\t')
                yield reading
                yield surface


def references(src, training=None):
    yield 'evaluation', evaluations(src)
    yield 'examples', examples(src)
    yield 'source drafts', source_drafts(src)
    yield 'collocations', collocations(src)
    yield 'registered', registered(src)
    if training:
        yield 'recovered', recovered(training)


TO_KANA = {v: k for k, v in T.items()}
TO_KANA['xtu'] = 'っ'


def decode_romaji(s):
    """Check the recorded key sequence independently of any text conversion."""
    result = []
    while s:
        if s.startswith('nn'):
            result.append('ん')
            s = s[2:]
        elif len(s) > 1 and s[0] == s[1] and s[0] in 'bcdfghjklmpqrstvwxyz':
            result.append('っ')
            s = s[1:]
        else:
            for n in range(min(3, len(s)), 0, -1):
                if (kana := TO_KANA.get(s[:n])):
                    result.append(kana)
                    s = s[n:]
                    break
            else:
                assert s.startswith('n'), s
                result.append('ん')
                s = s[1:]
    return ''.join(result)


# Additional readings reviewed for this set, used only to check annotation.
ADDITIONAL = {'腹': 'なか', '詰替用': 'つめかえよう', '戸': 'ど', '本当': 'ほんと',
              '聴': 'ぎ', '聞': 'ぎ', '肩甲': 'けんこう', '飯': 'はん', '健診': 'けんしん', '停': 'てい'}


def spell_numbers(text):
    def spell(match):
        n = int(match.group(0))
        assert 0 < n < 100
        tens, units = divmod(n, 10)
        a = '' if not tens else '十' if tens == 1 else str(tens).translate(DIGITS) + '十'
        return a + (str(units).translate(DIGITS) if units else '')
    return re.sub('[0-9０-９]+', spell, text)


def pronunciations(src, surfaces):
    """Collect possible readings of words. No candidate ranks or costs are used."""
    words = {s[i:j] for s in map(spell_numbers, surfaces) for i in range(len(s))
             if KANJI.match(s[i]) for j in range(i+1, min(i+10, len(s))+1)}
    lex = defaultdict(set)
    data = (src / 'dict/addy_stat.bin').read_bytes()
    header = struct.unpack_from('<4s15I', data)
    assert header[:2] == (b'ADST', 1)
    index, tokens, kpool, spool = header[10:14]
    for i in range(header[3]):
        ko, kl, tc, first = struct.unpack_from('<IHHI', data, index + 12*i)
        for ti in range(first, first+tc):
            sl, so = struct.unpack_from('<HI', data, tokens + 12*ti + 6)
            surface = data[spool+2*so:spool+2*(so+sl)].decode('utf-16le')
            if surface in words:
                kana = data[kpool+2*ko:kpool+2*(ko+kl)].decode('utf-16le')
                lex[surface].add(kana)
    for word, readings in ADDITIONAL.items():
        lex[word].update(readings.split())
    return lex


def pronunciation_matcher(lex):
    @lru_cache(maxsize=100000)
    def can_read(s, kana):
        # A path must explain the whole surface and the whole reading.
        s = spell_numbers(s)
        while s and not KANJI.match(s[0]):
            if s[0].translate(KATA) != kana[:1]:
                return False
            s, kana = s[1:], kana[1:]
        if not s:
            return not kana
        for n in range(min(len(s), 10), 0, -1):
            for pron in lex.get(s[:n], ()):
                if kana.startswith(pron) and can_read(s[n:], kana[len(pron):]):
                    return True
        return False
    return can_read


def target_readings(yomi, surfaces, mark, can_read):
    # A complete pronunciation path must cross both edges of the target.
    valid = set()
    for start in range(len(yomi)):
        for end in range(start+1, min(len(yomi), start+12)+1):
            pron = yomi[start:end]
            if yomi.find(pron) != start or yomi.rfind(pron) != start or not can_read(mark, pron):
                continue
            for s in surfaces:
                left, right = s.split(mark)
                if not (can_read(left, yomi[:start]) and can_read(right, yomi[end:])):
                    break
            else:
                valid.add(pron)
    return valid


def validate_pair(rows, can_read):
    assert len(rows) == 2 and rows[0][3] != rows[1][3], rows
    common = []
    for i, (_, kana, surfaces, mark) in enumerate(rows):
        other = rows[1-i][3]
        assert KANJI.search(mark) and all(s.count(mark) == 1 for s in surfaces), rows
        # compare.py reports mark containment as a secondary measure.
        # A fragment identical to the partner or hidden in the rest of
        # either surface would make that measure unreliable.
        assert all(other not in s for s in surfaces), rows
        assert all(mark not in s.replace(mark, other) for s in surfaces), rows
        correct = {norm(s) for s in surfaces}
        assert norm(kana) not in correct, rows
        assert not any(norm(s.replace(mark, other)) in correct for s in surfaces), rows
        common.append(target_readings(kana, surfaces, mark, can_read))
    shared = common[0] & common[1]
    assert len(shared) == 1, (rows, common)
    pron = next(iter(shared))
    for _, _, surfaces, mark in rows:
        correct = {norm(s) for s in surfaces}
        assert not any(norm(s.replace(mark, pron)) in correct for s in surfaces), rows
    return pron


def check_row(row, name, can_read):
    raw, kana, surfaces, label = row
    assert KANA.fullmatch(kana) and raw == conv(kana) and decode_romaji(raw) == kana, row
    assert len(set(surfaces)) == len(surfaces) and all(surfaces), row
    assert all(not re.search(r'[\s|]', s) and unicodedata.is_normalized('NFC', s) for s in surfaces), row
    assert all(can_read(s, kana) for s in surfaces), row
    if name != 'senses138':
        assert re.fullmatch('(基礎|応用|難問)_.+', label), row
        if name == 'short138':
            assert 2 <= len(kana) <= 12, row
        else:
            assert 20 <= len(kana) <= 64, row


def file_rows(path):
    buf = path.read_bytes()
    assert buf.endswith(b'\n') and b'\r' not in buf and not buf.startswith(b'\xef\xbb\xbf')
    hexdigest = hashlib.sha256(buf).hexdigest()
    assert hexdigest == FROZEN[path.stem], f'{path.name} has changed: {hexdigest}'
    rows = []
    for line in buf.decode('utf-8').splitlines():
        raw, kana, answers, label = line.split('\t')
        rows.append((raw, kana, answers.split(' || '), label))
    lengths = [len(row[1]) for row in rows]
    print(path.name, len(rows), 'rows,', sum(len(row[2]) for row in rows), 'spellings,',
          'length min/median/max', min(lengths), statistics.median(lengths), max(lengths))
    print(len(buf), 'bytes, SHA-256', hexdigest)
    return rows


def describe(name, rows):
    lengths = [len(r[1]) for r in rows]
    plain = [len(PUNCT.sub('', unicodedata.normalize('NFKC', r[1]))) for r in rows]
    bins = {
        'short138': [(2, 2), (3, 6), (7, 9), (10, 12)],
        'long138': [(20, 29), (30, 39), (40, 49), (50, 64)],
        'senses138': [(9, 12), (13, 16), (17, 19), (20, 23)],
    }[name]
    counts = {f'{lo}-{hi}': sum(lo <= n <= hi for n in lengths) for lo, hi in bins}
    assert sum(counts.values()) == len(rows)
    raw = sum(kana in surfaces for _, kana, surfaces, _ in rows)
    unchanged = sum(norm(kana) in set(map(norm, surfaces)) for _, kana, surfaces, _ in rows)
    print(name, 'reading lengths', counts, 'unpunctuated', sum(a == b for a, b in zip(lengths, plain)))
    print('Without punctuation min/median/max', min(plain), statistics.median(plain), max(plain))
    print('Reading accepted as is, raw/normalized', raw, unchanged)


def sample_rows(path):
    """Only the input reading and reference answers. Never inspect a build's predictions."""
    if path.suffix == '.json':
        for _, kana, answers, _ in json.loads(path.read_text(encoding='utf-8-sig')):
            yield kana, answers.split(' || ')
    elif path.suffix == '.tsv':
        with path.open(encoding='utf-8-sig') as f:
            for line in f:
                if line.startswith('#') or not line.strip():
                    continue
                _, kana, answers, _ = line.rstrip('\n').split('\t')
                yield kana, answers.split(' || ')
    else:
        raise ValueError('Expected training JSON or four-column input TSV')


def samples(path):
    for kana, surfaces in sample_rows(path):
        yield kana
        yield from surfaces


def compare_extra(paths, datasets):
    # Files written independently during development can be checked even
    # after freezing the evaluation. Report counts without changing any row.
    signatures = defaultdict(set)
    for name, rows in datasets.items():
        for i, (_, kana, surfaces, _) in enumerate(rows):
            for value in (kana, *surfaces):
                signatures[key(value)].add((name, i))
    lookup = lru_cache(maxsize=50000)(key)
    combined = set()
    for path in paths:
        hits = set()
        count = 0
        for item in samples(path):
            count += 1
            hits.update(signatures.get(lookup(item), ()))
        combined.update(hits)
        counts = Counter(n for n, _ in hits)
        print(path.parent.name + '/' + path.name, count, 'strings, overlapping rows',
              {name: counts[name] for name in FILES})
    print('Union of overlapping rows', len(combined), 'including',
          len({i//2 for n, i in combined if n == 'senses138'}), 'affected pairs')


def main():
    if not __debug__:
        raise RuntimeError('Run without -O. Assertion checks must remain enabled.')
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--source', type=Path, default=PREV, help='Reference tree')
    p.add_argument('--training', type=Path, help='Additionally check recovered training text')
    p.add_argument('--sets', type=Path, default=HERE, help='Directory with the three TSV files')
    p.add_argument('--quick', action='store_true', help='Skip overlap test against the reference tree')
    p.add_argument('--extra', type=Path, nargs='+', metavar='FILE',
                   help='Report overlaps with additional four-column TSV input or training JSON')
    opt = p.parse_args()
    if opt.quick and opt.training:
        p.error('--training requires a full overlap check. Omit --quick.')
    datasets = {name: file_rows(opt.sets / f'{name}.tsv') for name in FILES}
    texts = {s for rows in datasets.values() for _, _, alt, _ in rows for s in alt}
    can_read = pronunciation_matcher(pronunciations(opt.source, texts))
    seen, raw_input = set(), set()
    for name, rows in datasets.items():
        describe(name, rows)
        for row in rows:
            check_row(row, name, can_read)
            raw, kana, surfaces, _ = row
            signatures = {key(kana), *map(key, surfaces)}
            assert '' not in signatures and not (seen & signatures) and raw not in raw_input, row
            seen.update(signatures)
            raw_input.add(raw)
        if name == 'senses138':
            readings = [validate_pair(rows[i:i+2], can_read) for i in range(0, len(rows), 2)]
            print(len(readings), 'pairs,', len(set(readings)), 'distinct focus readings')
            targets = {(y, *sorted((rows[2*i][3], rows[2*i+1][3]))) for i, y in enumerate(readings)}
            print(len(targets), 'distinct reading and target combinations')
            starts = ends = inside = 0
            for i, pron in enumerate(readings):
                pair = rows[2*i:2*i+2]
                starts += all(r[1].startswith(pron) for r in pair)
                ends += all(r[1].endswith(pron) for r in pair)
                inside += all(not r[1].startswith(pron) and not r[1].endswith(pron) for r in pair)
            print('Pair positions: both initial', starts, 'both final', ends, 'both internal', inside,
                  'mixed', len(readings) - starts - ends - inside)
        else:
            print(len({r[3].split('_')[1] for r in rows}), 'domains, difficulties',
                  dict(Counter(r[3].split('_')[0] for r in rows)))
    print('Passed format, pronunciation, duplicate, and contrast checks.', flush=True)
    if opt.extra:
        compare_extra(opt.extra, datasets)
    if not opt.quick:
        total = 0
        for label, values in references(opt.source, opt.training):
            n = hits = 0
            for value in values:
                n += 1
                hits += key(value) in seen
            print(label, n, 'strings,', hits, 'overlaps', flush=True)
            assert n == REFERENCE_SIZES[label], (label, 'unexpected reference count', n)
            assert hits == 0, label
            total += n
        print(total, 'reference strings, including repetitions, no whole-row overlap')


if __name__ == '__main__':
    main()
