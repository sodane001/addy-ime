r"""mdset.py <out folder> : sentences of the project's own documents (other kind of text than the written sentences) with readings by reader.exe -> f0.tsv"""
import sys, os, re, glob, subprocess, random
N = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, N)
from txprep import FIX, HIRE, OKCH
from mkt import V, V11
sys.path.insert(0, V + r"\tools\sim")
from kana2romaji import conv
O = sys.argv[1]; os.makedirs(O, exist_ok=True); R = r"D:\自作ソフト\Addy IME"; S = {}
for p in glob.glob(R + r"\メモ\*.md") + glob.glob(R + r"\仕様\**\*.md", recursive=True) + [R + r"\README.md"]:
    for l in open(p, encoding="utf-8-sig", errors="ignore"):
        l = re.sub(r"\*\*|`|^\s*[-*#>0-9. ]+", "", l.strip())
        if "|" in l or "→" in l: continue
        for x in re.split("[。：:（）()「」]", l):
            x = x.strip(" 　、")
            if 9 <= len(x) <= 44 and re.fullmatch("[ぁ-ゖァ-ヺー一-鿿々〆ヶ、]+", x) and re.search("[ぁ-ゖ]", x) and re.search("[一-鿿]", x): S.setdefault(x, os.path.basename(p))
L = sorted(S); random.seed(3); random.shuffle(L); L = L[:5000]; f = O + r"\r"
open(f + ".txt", "w", encoding="utf-8", newline="\n").writelines(x + "\n" for x in L)
subprocess.run([N + r"\reader.exe", V11 + r"\dict", f + ".txt", f + ".tsv"], stdout=subprocess.DEVNULL); n = 0
with open(O + r"\f0.tsv", "w", encoding="utf-8", newline="\n") as o:
    for l in open(f + ".tsv", encoding="utf-8"):
        c = l.rstrip("\n").split("\t"); x = c[0]
        if not c[1] or not OKCH.fullmatch(x): continue
        w = c[3]
        for p, q in FIX: w = w.replace(p, q)
        w = HIRE.sub(r"\1/いれ", w); r = "".join(y.rsplit("/", 1)[1] for y in w.split(" ") if y)
        if re.fullmatch(r"[\u3041-\u3096ー、。？！]+", r): o.write(f"{conv(r)}\t{r}\t{x}\t{S[x]}\n"); n += 1
print(len(S), "sentences found,", n, "used")
