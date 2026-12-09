"""Aggregate systematic conversion errors.
usage: python -I errstat.py <input.tsv> <out.tsv> <report.txt> [holdout_cats] [--ref out_ref.tsv]
Counts (expected fragment -> committed fragment) pairs over DEV failures (difflib alignment on normalized text),
with one example each. With --ref, also splits failures into "ref correct" vs "ref also wrong".
"""
import sys, difflib, collections
sys.path.insert(0, __import__("os").path.dirname(__file__))
from score import norm


def frags(a, b):
    sm = difflib.SequenceMatcher(None, a, b, autojunk=False)
    out = []
    for op, i1, i2, j1, j2 in sm.get_opcodes():
        if op == "equal":
            continue
        # widen by 1 char of context on each side for readability
        out.append((a[max(0, i1 - 1):i2 + 1], b[max(0, j1 - 1):j2 + 1]))
    return out


def main():
    src, simout, rep = sys.argv[1:4]
    holdout = set(sys.argv[4].split(",")) if len(sys.argv) > 4 and not sys.argv[4].startswith("--") else set()
    ref = None
    if "--ref" in sys.argv:
        ref = [l.rstrip("\n").split("\t") for l in open(sys.argv[sys.argv.index("--ref") + 1], encoding="utf-8") if l.strip()]
    cats = [l.rstrip("\n").split("\t")[3] for l in open(src, encoding="utf-8") if l.strip()]
    rows = [l.rstrip("\n").split("\t") for l in open(simout, encoding="utf-8") if l.strip()]
    cnt = collections.Counter()
    ex = {}
    refok = refbad = 0
    for idx, (cat, r) in enumerate(zip(cats, rows)):
        if cat in holdout:
            continue
        exp, got = r[2], r[3]
        alts = [norm(e) for e in exp.split(" || ")]
        g = norm(got)
        if g in alts:
            continue
        if ref is not None:
            if norm(ref[idx][3]) in alts: refok += 1
            else: refbad += 1
        best = min(alts, key=lambda a: -difflib.SequenceMatcher(None, a, g).ratio())
        for f in frags(best, g):
            cnt[f] += 1
            ex.setdefault(f, (r[1], exp, got, r[5] if len(r) > 5 else "", r[6] if len(r) > 6 else ""))
    with open(rep, "w", encoding="utf-8") as f:
        if ref is not None:
            f.write(f"ref correct: {refok}  ref also wrong: {refbad}\n")
        for (a, b), c in cnt.most_common(400):
            k, e, g, cl, cd = ex[(a, b)]
            f.write(f"{c}\t{a} → {b}\t| {k} | 期待 {e} | 結果 {g} | {cl} | {cd[:160]}\n")
    print("distinct", len(cnt))


if __name__ == "__main__":
    main()
