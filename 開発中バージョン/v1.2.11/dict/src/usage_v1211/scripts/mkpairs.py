r"""mkpairs.py <outputs dir\n> <out.tsv> [older pairs files ...] : homophones that are mixed up in the usage texts: times, right, wrong, example (with the clause passes and everything); pairs of the older files count less"""
import sys, functools, difflib, collections, re, glob
sys.path.insert(0, r"D:\自作ソフト\Addy IME\開発中バージョン\v1.2.10\tools\sim")
from score import norm as n0
norm = functools.lru_cache(None)(n0); P, out = sys.argv[1:3]; KJ = re.compile("[\u4e00-\u9fff\u3005]"); HK = re.compile("[\u3041-\u3096]"); C = collections.Counter(); X = {}
for s in [f"f{i}" for i in range(10)] + [f"d{i}" for i in range(2, 12)] + ["d12", "p2"]:
    for l in open(f"{P}_{s}.tsv", encoding="utf-8"):
        c = l.rstrip("\n").split("\t"); E = c[2].split(" || ")
        if norm(c[3]) in [norm(e) for e in E]: continue
        e, g = E[0], c[3]; ops = [o for o in difflib.SequenceMatcher(None, e, g, autojunk=False).get_opcodes() if o[0] != "equal"]
        if len(ops) > 2: continue
        for t, i1, i2, j1, j2 in ops:
            while i1 > 0 and j1 > 0 and KJ.match(e[i1 - 1]) and e[i1 - 1] == g[j1 - 1]: i1 -= 1; j1 -= 1
            while i2 < len(e) and j2 < len(g) and KJ.match(e[i2]) and e[i2] == g[j2]: i2 += 1; j2 += 1
            # the ending of a verb or an adjective: up to two Kana
            k = 0
            while k < 2 and i2 < len(e) and j2 < len(g) and HK.match(e[i2]) and e[i2] == g[j2] and e[i2] not in "はがをにでのともへや": i2 += 1; j2 += 1; k += 1
            x, y = e[i1:i2], g[j1:j2]
            if KJ.search(x) and KJ.search(y) and len(x) <= 6 and len(y) <= 6: C[x, y] += 1; X.setdefault((x, y), e)
with open(out, "w", encoding="utf-8", newline="\n") as o:
    for (x, y), n in C.most_common(): o.write(f"{n}\t{x}\t{y}\t{X[x, y]}\n")
print(len(C), "pairs,", sum(C.values()), "times;", {k: sum(1 for v in C.values() if v >= k) for k in (2, 3, 5, 10, 20)}); print(" ".join(f"{x}→{y}:{n}" for (x, y), n in C.most_common(70)))
