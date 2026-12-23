r"""strict.py <folder>\<n> <sets> [<folder>\<n> of an older version] [--lim n] : right letter by letter / right with the spellings that count as equal, and which spelling is written instead of which (d13: counts only)"""
import sys, functools, difflib, collections, re, os
sys.path.insert(0, r"D:\自作ソフト\Addy IME\開発中バージョン\v1.2.10\tools\sim")
from score import norm as n0
norm = functools.lru_cache(None)(n0)
a = sys.argv[1:]; lim = int(a[a.index("--lim") + 1]) if "--lim" in a else 40
if "--lim" in a: i = a.index("--lim"); del a[i:i + 2]
sets = a[1].replace("tx", ",".join(f"f{i}" for i in range(10))).split(",")
KJ = re.compile("[\u4e00-\u9fff\u3005]"); HI = re.compile("[\u3041-\u3096]")
def run(P):
    ex = eq = tot = 0; cnt = collections.Counter(); sam = {}; per = collections.Counter()
    for s in sets:
        f = f"{P}_{s}.tsv"
        if not os.path.exists(f): continue
        for l in open(f, encoding="utf-8"):
            c = l.rstrip("\n").split("\t"); E = c[2].split(" || "); tot += 1
            if c[3] in E: ex += 1; eq += 1; per[s] += 1; continue
            if norm(c[3]) not in [norm(e) for e in E]: continue
            eq += 1
            if s in ("d13", "c14"): continue
            e = max(E, key=lambda e: difflib.SequenceMatcher(None, e, c[3], autojunk=False).ratio()) if len(E) > 1 else E[0]
            for t, i1, i2, j1, j2 in difflib.SequenceMatcher(None, e, c[3], autojunk=False).get_opcodes():
                if t == "equal": continue
                while i1 > 0 and j1 > 0 and KJ.match(e[i1 - 1]) and e[i1 - 1] == c[3][j1 - 1]: i1 -= 1; j1 -= 1
                while i2 < len(e) and j2 < len(c[3]) and KJ.match(e[i2]) and e[i2] == c[3][j2]: i2 += 1; j2 += 1
                k = (e[i1:i2], c[3][j1:j2]); cnt[k] += 1; sam.setdefault(k, e[max(0, i1 - 6):i2 + 5] + "⇒" + c[3][max(0, j1 - 2):j2 + 3])
    return tot, ex, eq, cnt, sam, per
r = run(a[0]); print(f"{a[0]}: {r[0]} sentences, letter by letter {r[1]}, with equal spellings {r[2]} | " + " ".join(f"{k} {v}" for k, v in r[5].items() if not k.startswith("f")))
if len(a) > 2:
    q = run(a[2]); print(f"{a[2]}: {q[0]} sentences, letter by letter {q[1]}, with equal spellings {q[2]} | " + " ".join(f"{k} {v}" for k, v in q[5].items() if not k.startswith("f")))
    print("more often than before: " + " | ".join(f"{x}→{y} {q[3][x, y]}⇒{r[3][x, y]}" for (x, y), n in sorted(r[3].items(), key=lambda z: q[3][z[0]] - z[1])[:lim]))
print("most often: " + " | ".join(f"{x}→{y} {n}/{r[3][y, x]}" for (x, y), n in r[3].most_common(lim)))
