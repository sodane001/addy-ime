"""Addy IME v1.2.6: compare two simulator outputs of the same input sentence by sentence.
usage: python -I -X utf8 pairdiff.py <input.tsv> <outA.tsv> <outB.tsv> [holdout_cats] [--show N]
Prints counts: both ok / only A ok / only B ok / both wrong (DEV only when holdout cats are given).
--show N prints up to N 'only A ok' and 'only B ok' examples (never on confirm-only sets).
"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from score import norm

args = [x for x in sys.argv[1:] if not x.startswith("--")]
show = int(sys.argv[sys.argv.index("--show") + 1]) if "--show" in sys.argv else 0
if show:
    args.remove(str(show))
src, a, b = args[:3]
hold = set(args[3].split(",")) if len(args) > 3 else set()
cats = [l.rstrip("\n").split("\t")[3] for l in open(src, encoding="utf-8") if l.strip()]
ra = [l.rstrip("\n").split("\t") for l in open(a, encoding="utf-8") if l.strip()]
rb = [l.rstrip("\n").split("\t") for l in open(b, encoding="utf-8") if l.strip()]
c = [0, 0, 0, 0]
exa, exb = [], []
for cat, x, y in zip(cats, ra, rb):
    if cat in hold:
        continue
    alts = [norm(e) for e in x[2].split(" || ")]
    oa, ob = norm(x[3]) in alts, norm(y[3]) in alts
    c[(0 if oa else 2) + (0 if ob else 1)] += 1
    if oa and not ob:
        exa.append(f"{x[2].split(' || ')[0]}\n     A {x[3]}\n     B {y[3]}")
    if ob and not oa:
        exb.append(f"{x[2].split(' || ')[0]}\n     A {x[3]}\n     B {y[3]}")
print(f"both {c[0]}  onlyA {c[1]}  onlyB {c[2]}  none {c[3]}")
if show:
    print("== only A ok")
    for e in exa[:show]:
        print("  " + e)
    print("== only B ok")
    for e in exb[:show]:
        print("  " + e)
