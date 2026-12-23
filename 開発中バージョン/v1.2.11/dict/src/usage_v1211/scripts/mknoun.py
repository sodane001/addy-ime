r"""mknoun.py <folds folder> : the nouns of the clauses, typed alone, without their particles: n<j>.tsv, nd<i>.tsv, np2.tsv (after mkalone.py; tx: about one of a sentence, the others all)"""
import sys, os, re, random, zlib
N = os.path.dirname(os.path.abspath(__file__)); V11 = r"D:\自作ソフト\Addy IME\開発中バージョン\v1.2.11"; O = sys.argv[1]; W = N + r"\cl2"; sys.path.insert(0, V11 + r"\tools\sim")
from kana2romaji import conv
for s in [f"f{j}" for j in range(10)] + [f"d{i}" for i in range(2, 14)] + ["p2"]:
    R = [l.rstrip("\n").split("\t") for l in open(W + rf"\noun_{s}.tsv", encoding="utf-8")]; R = [r for r in R if len(r[0]) >= 2 and re.fullmatch("[ぁ-ゖー]+", r[0])]
    if s[0] == "f" and len(R) > 17000: R = random.Random(zlib.crc32(s.encode())).sample(R, 17000)
    to = s[1:] if s[0] == "f" else s; open(O + rf"\n{to}.tsv", "w", encoding="utf-8", newline="\n").writelines(f"{conv(r[0])}\t{r[0]}\t{r[1]}\t{s}\n" for r in R); print(s, len(R), end=" | ")
print()
