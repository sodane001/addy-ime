r"""tryit.py <sim.exe> <dict folder> <tune> <readings file or reading,reading,...> : converts readings and prints text, clauses and logs"""
import sys, os, subprocess
sys.path.insert(0, r"D:\自作ソフト\Addy IME\開発中バージョン\v1.2.10\tools\sim")
from kana2romaji import conv
N = os.path.dirname(os.path.abspath(__file__)); sim, d, tune, what = sys.argv[1:5]
L = [l.strip() for l in open(what, encoding="utf-8")] if os.path.exists(what) else what.split(",")
open(N + r"\ti.tsv", "w", encoding="utf-8", newline="\n").writelines(f"{conv(r)}\t{r}\tx\n" for r in L if r)
subprocess.run([sim, d, N + r"\ti.tsv", N + r"\to.tsv", os.environ.get("MS", "0")], env=dict(os.environ, ADDY_TUNE=tune), stdout=subprocess.DEVNULL)
for l in open(N + r"\to.tsv", encoding="utf-8"):
    c = l.rstrip("\n").split("\t"); print(c[3], "||", c[5] if len(c) > 5 else "", "||", c[7] if len(c) > 7 else "")
