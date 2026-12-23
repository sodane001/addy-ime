r"""mkcat.py [min count] [writers] : the content words (units) that need a class -> words_k1 ... k12.txt, keys.tsv (shown form <TAB> key), checkcat.py"""
import sys, os, collections
HERE = os.path.dirname(os.path.abspath(__file__)); N = os.path.dirname(HERE)
MIN = int(sys.argv[1]) if len(sys.argv) > 1 else 2; W = int(sys.argv[2]) if len(sys.argv) > 2 else 12
C = collections.Counter()
for l in open(N + r"\units_all2.tsv", encoding="utf-8"):
    c = l.rstrip("\n").split("\t")
    if len(c) > 2:
        for u in set(c[2].split(" ")): C[u] += 1
C.pop("", None)
END = {"一": "る", "カ": "く", "ガ": "ぐ", "サ": "す", "タ": "つ", "ナ": "ぬ", "バ": "ぶ", "マ": "む", "ラ": "る", "ワ": "う", "ハ": "う", "ア": "う", "形": "い", "五": "る"}
def show(u):
    if u[0] == "K":
        if u[1] in "vj" and len(u) > 3: return u[2:-1] + END.get(u[-1], "〜")
        return u[1:]
    if u[0] in "vj": return u[1:] + "〜"
    return u[1:]
D = collections.defaultdict(list)
for u, n in C.items():
    if n >= MIN: D[show(u)].append(u)
words = sorted(D, key=lambda w: w)
with open(HERE + r"\keys.tsv", "w", encoding="utf-8", newline="\n") as o:
    for w in words: o.write(w + "\t" + " ".join(D[w]) + "\n")
print(len(C), "units,", sum(1 for v in C.values() if v >= MIN), "with at least", MIN, "->", len(words), "shown words")
k = (len(words) + W - 1) // W
for i in range(W):
    p = words[i * k:(i + 1) * k]; open(HERE + rf"\words_k{i + 1}.txt", "w", encoding="utf-8", newline="\n").write("".join(w + "\n" for w in p)); print(f"k{i + 1}: {len(p)} {p[0]} ... {p[-1]}")
