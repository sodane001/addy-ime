"""Addy IME v1.2.3: 2 つのシミュレーション出力を比べ、直った文と壊れた文を数える（--list で中身も出す）。
usage: python -I -X utf8 cmp.py <in.tsv> <out_before.tsv> <out_after.tsv> [--list] [skip_cats=comma list]
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from score import norm


def main():
    src, a, b = sys.argv[1:4]
    show = "--list" in sys.argv
    skip = set()
    for x in sys.argv[4:]:
        if x != "--list":
            skip = set(x.split(","))
    cats = [l.rstrip("\n").split("\t")[3] for l in open(src, encoding="utf-8") if l.strip()]
    ra = [l.rstrip("\n").split("\t") for l in open(a, encoding="utf-8") if l.strip()]
    rb = [l.rstrip("\n").split("\t") for l in open(b, encoding="utf-8") if l.strip()]
    assert len(cats) == len(ra) == len(rb), (len(cats), len(ra), len(rb))
    fixed, broken = [], []
    for cat, x, y in zip(cats, ra, rb):
        if cat in skip:
            continue
        alts = [norm(e) for e in x[2].split(" || ")]
        oa, ob = norm(x[3]) in alts, norm(y[3]) in alts
        if ob and not oa: fixed.append((cat, x[2], x[3], y[3]))
        if oa and not ob: broken.append((cat, x[2], x[3], y[3]))
    if show:
        for name, lst in (("直った", fixed), ("壊れた", broken)):
            print(f"=== {name} {len(lst)} ===")
            for cat, exp, before, after in lst:
                print(f"[{cat}] 期待: {exp.split(' || ')[0]}\n    前: {before}\n    後: {after}")
    else:
        print(f"+{len(fixed)}/-{len(broken)}")


if __name__ == "__main__":
    main()
