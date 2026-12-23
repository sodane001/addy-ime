r"""mkwords.py <folds folder> : dictionary words typed alone (tools\clause\words\dictionary.tsv: readings with one clearly commonest spelling), in ten parts: w<j>.tsv; and the test lists of places and people: tplaces.tsv, tpeople.tsv"""
import sys, os, re, zlib
N = os.path.dirname(os.path.abspath(__file__)); V11 = r"D:\自作ソフト\Addy IME\開発中バージョン\v1.2.11"; O = sys.argv[1]; sys.path.insert(0, V11 + r"\tools\sim")
from kana2romaji import conv
out = [[] for _ in range(10)]
def rows(name): return [l.rstrip("\n").split("\t") for l in open(V11 + rf"\tools\clause\words\{name}.tsv", encoding="utf-8")]
for r in rows("dictionary"):
    if len(r[0]) >= 2 and re.fullmatch("[ぁ-ゖー]+", r[0]): out[zlib.crc32(r[0].encode()) % 10].append(f"{conv(r[0])}\t{r[0]}\t{r[1]}\tw\n")
for j, o in enumerate(out): open(O + rf"\w{j}.tsv", "w", encoding="utf-8", newline="\n").writelines(o)
for name in ("places", "people"): open(O + rf"\t{name}.tsv", "w", encoding="utf-8", newline="\n").writelines(f"{conv(r[0])}\t{r[0]}\t{r[1]}\tt\n" for r in rows(name) if re.fullmatch("[ぁ-ゖー]+", r[0]))
print([len(o) for o in out])
