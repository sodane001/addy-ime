r"""spot.py <sim.exe> <dict> [tune] [file] : my own list of everyday phrases: which are not converted as expected"""
import sys, os, subprocess
sys.path.insert(0, r"D:\自作ソフト\Addy IME\開発中バージョン\v1.2.10\tools\sim")
from kana2romaji import conv
from score import norm
N = os.path.dirname(os.path.abspath(__file__)); sim, d = sys.argv[1:3]; tune = sys.argv[3] if len(sys.argv) > 3 else "-"; f = sys.argv[4] if len(sys.argv) > 4 else N + r"\spot.tsv"
L = [l.rstrip("\n").lstrip("\ufeff").split("\t") for l in open(f, encoding="utf-8") if "\t" in l]
open(N + r"\ti.tsv", "w", encoding="utf-8", newline="\n").writelines(f"{conv(c[0])}\t{c[0]}\t{c[1]}\n" for c in L)
subprocess.run([sim, d, N + r"\ti.tsv", N + r"\to.tsv", os.environ.get("MS", "0")], env=dict(os.environ, ADDY_TUNE=tune), stdout=subprocess.DEVNULL)
ok = 0
for l, c in zip(open(N + r"\to.tsv", encoding="utf-8"), L):
    o = l.rstrip("\n").split("\t"); E = [norm(e) for e in c[1].split(" || ")]
    if norm(o[3]) in E: ok += 1
    else: print(f"{c[0]}: {o[3]}  (expected {c[1]})", "||", o[7] if len(o) > 7 and tune != "-" else "")
print(ok, "of", len(L))
