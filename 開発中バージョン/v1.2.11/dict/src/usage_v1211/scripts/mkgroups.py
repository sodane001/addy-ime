r"""mkgroups.py : groups of spellings with the same reading that are still mixed up (outputs of r20 with w8r on the usage texts, dev and tuning sets)"""
import re, subprocess, sys, collections, os
N = os.path.dirname(os.path.abspath(__file__))
C = collections.Counter(); EX = collections.defaultdict(list)
for sets, mn, w in (("tx", 5, 1), ("d12,p2,d2,d3,d4,d5,d6,d7,d8,d9,d10,d11", 1, 4)):
    o = subprocess.run([sys.executable, "-X", "utf8", N + r"\errpairs.py", N + r"\pn_r20w8\0", sets, "--kind", "homo", "--min", str(mn), "--lim", "3000"], capture_output=True, text=True, encoding="utf-8").stdout
    for l in o.split("\n"):
        m = re.match(r"homo (.+?)→(.+?) (\d+) \| (.*)", l)
        if not m: continue
        a, b, n, e = m.groups()
        if re.search("[0-9０-９A-Za-z]", a + b): continue
        C[(a, b)] += w * int(n); EX[(a, b)] += e.split(" / ")[:2]
print(len(C), "pairs", sum(C.values()))
SKIP = re.compile("供|達|味噌|茶碗|付味|歯磨|片付|時間|客様|街並|町並|隙|川原|河原|気付|気づ|手描|[一二三四五六七八九十百千]")
P = {}
def root(x):
    while P.setdefault(x, x) != x: x = P[x]
    return x
G = collections.Counter(); W = collections.defaultdict(collections.Counter)
kan = lambda s: re.sub("[^\u4e00-\u9fff々]", "", s)
for (a, b), n in C.most_common():
    if SKIP.search(a + b): continue
    x, y = kan(a), kan(b)
    if not x or not y or x == y or x in y or y in x: continue
    P[root(x)] = root(y); W[x][a] += n; W[y][b] += n; G[x] += n
S = collections.defaultdict(list)
for x in P: S[root(x)].append(x)
T = sorted(((sum(G[x] for x in v), sorted(v, key=lambda x: -G[x])) for v in S.values()), reverse=True)
print(len(T), "groups"); print("\n".join(f"{n}: {' '.join(v[:14])}" for n, v in T[:90]))
