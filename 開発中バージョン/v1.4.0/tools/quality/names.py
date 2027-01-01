"""Stress test name + honorific conversion and detect accidental rewrites of regular words.
See mozc_oss/id.def. Keep the old general-person set (1921) separate from
the surname set (1923). A real surname is a legitimate response to さん.
"""
import argparse
from collections import Counter, defaultdict
from pathlib import Path
import re
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools/sim'))
from kana2romaji import conv

LIST = ROOT / 'dict/src/usage_v133/lists/given_names.tsv'
GIVEN_ENDS = ('さんは', 'さんに', 'さんが', 'ちゃんは', 'くんは')
SURNAME_ENDS = ('さん', 'さんは', 'さんに', 'さんから', 'さま')


def lexicon():
    data = (ROOT / 'dict/addy_stat.bin').read_bytes()
    h = struct.unpack_from('<4s15I', data)
    assert h[0] == b'ADST' and h[1] == 1 and len(data) == h[-2]
    for off, n, count, start in struct.iter_unpack('<IHHI', data[h[10]:h[10]+h[3]*12]):
        p = h[12] + off*2
        r = data[p:p+2*n].decode('utf-16-le')
        if len(r)>12:
            continue
        for j in range(count):
            lid, rid, cost, length, pos = struct.unpack_from('<HHhHI', data, h[11]+(start+j)*12)
            if lid in (1921, 1922, 1923) or r.endswith(('さん','ちゃん','くん','さま')):
                p = h[13] + pos*2
                yield r, data[p:p+length*2].decode('utf-16-le'), cost, lid


def listed(source=LIST):
    return {r: [w for w in words if w] for r, *words in
            (s.split('\t') for s in source.read_text(encoding='utf-8-sig').splitlines() if s)}


def generate(work):
    initial = listed()
    own = listed(LIST.with_name('given_all.tsv'))
    given, surname, person, normal = (defaultdict(dict) for _ in range(4))
    for r, w, cost, lid in lexicon():
        if not re.fullmatch('[ぁ-ゖー]+', r):
            continue
        group = {1921: person, 1922: given, 1923: surname}.get(lid, normal)
        group[r][w] = min(cost, group[r].get(w, 99999))
    def by_cost(group, excluded, n):
        return sorted((r for r in group if r not in excluded), key=lambda r: min(group[r].values()))[:n]
    rows = []
    for kind, readings, endings in [('listed', initial, GIVEN_ENDS),
                                    ('additional', [r for r in own if r not in initial], GIVEN_ENDS),
                                    ('other', by_cost(given, own, 400), GIVEN_ENDS),
                                    ('person', by_cost(person, (), 600), SURNAME_ENDS),
                                    ('surname', by_cost(surname, (), 600), SURNAME_ENDS)]:
        for r in readings:
            kata = ''.join(chr(ord(c)+96) if 'ぁ'<=c<='ゖ' else c for c in r)
            names = list(dict.fromkeys([*own.get(r, ()), *person.get(r, ()), *surname.get(r, ()), *given.get(r, ())]))
            familiar = {'surname': surname, 'person': person, 'listed': own, 'additional': own, 'other': given}[kind].get(r, ())
            for end in endings:
                rows.append([r+end, kind, r, end, ','.join(names), ','.join(familiar), r+','+kata])
    for r, entries in normal.items():
        if len(r) < 3 or min(entries.values()) > 7000:
            continue
        bare = re.sub('(さん|ちゃん|くん|さま)$', '', r)
        if bare in own or bare in given or bare in surname:
            for end in ('', 'が'):
                rows.append([r+end, 'word', r, end, ','.join(entries), '', ''])
    with (work / 'name_input_all.tsv').open('w', encoding='utf8', newline='\n') as fp:
        for r, *fields in rows:
            print(conv(r), r, *fields, sep='\t', file=fp)


def record(row, text):
    _, r, kind, root, end, names, common, kana = row
    tails = {end, end.replace('くん', '君').replace('さま','様')}
    if kind == 'word':
        return 'ok' if any(text == w+end for w in names.split(',')) else 'X'
    for e in tails:
        if not text.endswith(e):
            continue
        w = text[:-len(e)]
        if w in common.split(','):
            return 'preferred'
        if w in names.split(','):
            return 'name'
        if w in kana.split(',') or re.fullmatch('[ぁ-ゖァ-ヶー]+',w):
            return 'kana'
    return 'X'


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('exe', type=Path)
    p.add_argument('tag')
    p.add_argument('--ms', type=int, default=0)
    p.add_argument('--base')
    p.add_argument('--dict', type=Path, default=ROOT / 'dict')
    p.add_argument('--work', type=Path, default=ROOT / 'build/lab')
    opt = p.parse_args()
    opt.work.mkdir(parents=True, exist_ok=True)
    inp = opt.work / 'name_input_all.tsv'
    if not inp.exists():
        generate(opt.work)
    def file(tag):
        return opt.work / f'names_{tag}_{opt.ms}.tsv'
    subprocess.run([opt.exe.resolve(), opt.dict, inp, file(opt.tag), str(opt.ms)], check=True)
    def outputs(name):
        return [l.split('\t') for l in file(name).read_text(encoding='utf8').splitlines()]
    data = [l.split('\t') for l in inp.read_text(encoding='utf8').splitlines()]
    got, prev = outputs(opt.tag), outputs(opt.base or opt.tag)
    assert len(data) == len(got) == len(prev)
    stats = defaultdict(Counter)
    with file(opt.tag).with_suffix('.diff').open('w', encoding='utf8', newline='\n') as fp:
        for row, a, b in zip(data, prev, got):
            assert a[1] == row[1] == b[1]
            old, new = record(row, a[3]), record(row, b[3])
            stats[row[2]][new] += 1
            stats[row[2]]['changed'] += a[3] != b[3]
            if not opt.base and new == 'X' or opt.base and a[3] != b[3]:
                print(row[2], row[1], old, new, a[3], b[3], b[5], b[6][:80], sep='\t', file=fp)
    for name, c in stats.items():
        print(name, dict(c))


if __name__ == '__main__':
    main()
