r"""errpairs.py <folder>\<n> <sets> [--kind kana|kanji|homo|all] [--min n] [--lim n] : what is written instead of what, most frequent first (differing parts widened to runs of Kanji and the Kana that follow)"""
import sys, functools, difflib, collections, re
sys.path.insert(0, r"D:\自作ソフト\Addy IME\開発中バージョン\v1.2.10\tools\sim")
from score import norm as n0
norm = functools.lru_cache(None)(n0)
a = sys.argv[1:]; P, sets = a[0], a[1]; kind = a[a.index("--kind") + 1] if "--kind" in a else "all"; least = int(a[a.index("--min") + 1]) if "--min" in a else 3; lim = int(a[a.index("--lim") + 1]) if "--lim" in a else 100
if sets == "tx": sets = ",".join(f"f{i}" for i in range(10))
KJ = re.compile("[\u4e00-\u9fff\u3005]"); HI = lambda t: all("\u3041" <= c <= "\u3096" or c == "\u30fc" for c in t)
cnt = collections.Counter(); ex = {}; wrong = tot = 0
for s in sets.split(","):
    for l in open(f"{P}_{s}.tsv", encoding="utf-8"):
        c = l.rstrip("\n").split("\t"); E = c[2].split(" || "); tot += 1
        if norm(c[3]) in [norm(e) for e in E]: continue
        wrong += 1; e = max(E, key=lambda e: difflib.SequenceMatcher(None, e, c[3], autojunk=False).ratio()) if len(E) > 1 else E[0]
        ops = [o for o in difflib.SequenceMatcher(None, e, c[3], autojunk=False).get_opcodes() if o[0] != "equal"]
        for t, i1, i2, j1, j2 in ops:
            while i1 > 0 and j1 > 0 and KJ.match(e[i1 - 1]) and e[i1 - 1] == c[3][j1 - 1]: i1 -= 1; j1 -= 1
            while i2 < len(e) and j2 < len(c[3]) and KJ.match(e[i2]) and e[i2] == c[3][j2]: i2 += 1; j2 += 1
            x, y = e[i1:i2], c[3][j1:j2]; hx, hy = bool(x) and HI(x), bool(y) and HI(y)
            k = "kana" if hx and KJ.search(y) else "kanji" if hy and KJ.search(x) else "homo" if KJ.search(x) and KJ.search(y) else "other"
            if kind != "all" and kind != k: continue
            q = (x, y); cnt[k, q] += 1; ex.setdefault((k, q), []).append(e[max(0, i1 - 9):i2 + 8] + " ⇒ " + c[3][max(0, j1 - 2):j2 + 2] + ("" if len(ops) == 1 else "*"))
print(tot, "sentences", wrong, "wrong |", {k: sum(n for (a, q), n in cnt.items() if a == k) for k in ("kana", "kanji", "homo", "other")})
for (k, (x, y)), n in cnt.most_common(lim):
    if n < least: break
    print(f"{k} {x}→{y} {n} | " + " / ".join(ex[k, (x, y)][:3]))
