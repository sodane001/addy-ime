"""Addy IME v1.2.3: 失敗文を「統計モデルから見た期待文の遠さ」で分類し、食い違った箇所（結果→期待）を集計する。
usage: python -I -X utf8 analyze.py <in.tsv> <sim_out.tsv> <oracle_out.tsv> <report.txt> [skip_cats=comma list]
  分類: S=EXP  モデルの最良解が期待文と同じ（調停やルールが壊した）
        NEAR   期待文のコストが最良解 +500 未満
        FAR    +500 以上
        UNREACH 期待文をモデルの格子で作れない（語彙がない／読みの打ち間違い）
"""
import collections, difflib, sys
sys.path.insert(0, __import__("os").path.dirname(__import__("os").path.abspath(__file__)))
from score import norm


def diffs(exp, got):
    out = []
    sm = difflib.SequenceMatcher(None, got, exp, autojunk=False)
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        if tag != "equal":
            out.append((got[i1:i2], exp[j1:j2]))
    return out


def main():
    src, simout, orac, rep = sys.argv[1:5]
    skip = set(sys.argv[5].split(",")) if len(sys.argv) > 5 else set()
    cats = [l.rstrip("\n").split("\t")[3] for l in open(src, encoding="utf-8") if l.strip()]
    rows = [l.rstrip("\n").split("\t") for l in open(simout, encoding="utf-8") if l.strip()]
    orc = [l.rstrip("\n").split("\t") for l in open(orac, encoding="utf-8") if l.strip()]
    assert len(cats) == len(rows) == len(orc), (len(cats), len(rows), len(orc))
    klass = collections.Counter(); pairs = collections.Counter(); items = []
    n = ok = 0
    for cat, r, o in zip(cats, rows, orc):
        if cat in skip:
            continue
        raw, kana, exp, got, path, clauses, cands = (r + [""] * 7)[:7]
        arb = r[7] if len(r) > 7 else ""
        n += 1
        alts = [norm(e) for e in exp.split(" || ")]
        g = norm(got)
        if g in alts:
            ok += 1; continue
        margin = int(o[2]); stat = o[3]
        if norm(stat) in alts: k = "S=EXP"
        elif margin < 0: k = "UNREACH"
        elif margin < 500: k = "NEAR"
        else: k = "FAR"
        klass[k] += 1
        best = min(exp.split(" || "), key=lambda a: sum(len(x) + len(y) for x, y in diffs(norm(a), g)))
        d = diffs(norm(best), g)
        for x, y in d:
            pairs[(x, y)] += 1
        items.append((k, cat, kana, best, got, stat, margin, clauses, arb, d))
    with open(rep, "w", encoding="utf-8") as f:
        f.write(f"文一致 {ok}/{n} ({100*ok/max(n,1):.1f}%)  失敗 {n-ok}: " + "  ".join(f"{k} {v}" for k, v in klass.most_common()) + "\n\n")
        f.write("=== 食い違い（結果 → 期待）の多い順 ===\n")
        for (x, y), c in pairs.most_common(80):
            if c < 2: break
            f.write(f"{c}\t{x or '∅'} → {y or '∅'}\n")
        for k in ("S=EXP", "NEAR", "FAR", "UNREACH"):
            f.write(f"\n=== {k} ===\n")
            for kk, cat, kana, best, got, stat, margin, clauses, arb, d in items:
                if kk != k: continue
                f.write(f"[{cat}] {kana}\n  期待: {best}\n  結果: {got}\n  統計: {stat}  (margin {margin})\n  文節: {clauses}\n")
                f.write("  差分: " + " / ".join(f"{x or '∅'}→{y or '∅'}" for x, y in d) + "\n")
                if arb: f.write(f"  調停: {arb}\n")
    print(f"ok {ok}/{n} ({100*ok/max(n,1):.1f}%) fail {n-ok} " + " ".join(f"{k}={v}" for k, v in klass.most_common()))


if __name__ == "__main__":
    main()
