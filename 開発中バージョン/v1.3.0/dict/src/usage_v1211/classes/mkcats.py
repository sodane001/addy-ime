r"""mkcats.py [out] : cat_k*.txt + keys.tsv -> cats.tsv (key of the content word <TAB> numbers), with a short statistic"""
import os, sys, glob, collections
H = os.path.dirname(os.path.abspath(__file__)); out = sys.argv[1] if len(sys.argv) > 1 else H + r"\cats.tsv"
K = dict(l.rstrip("\n").split("\t") for l in open(H + r"\keys.tsv", encoding="utf-8")); n = miss = 0; C = collections.Counter(); have = {}
for f in sorted(glob.glob(H + r"\cat_k*.txt")):
    if f[-6:-4] in ("_a", "_b", "_c", "_d", "_e", "_f"): continue
    for l in open(f, encoding="utf-8-sig"):
        c = l.rstrip("\r\n").split("\t")
        if len(c) != 2 or c[0] not in K: miss += 1; continue
        t = [x for x in c[1].split(" ") if x.isdigit()]
        if t: have[c[0]] = t
with open(out, "w", encoding="utf-8", newline="\n") as o:
    for w, t in have.items():
        t = [x for x in t if len(x) == 2] + [x for x in t if len(x) == 3]
        for k in K[w].split(" "): o.write(k + "\t" + " ".join(t) + "\n"); n += 1
        for x in t: C[x] += 1
print(len(K), "words,", len(have), "with classes,", n, "keys,", miss, "odd lines;", C.most_common(8), "rare:", [k for k, v in C.items() if v < 30])
