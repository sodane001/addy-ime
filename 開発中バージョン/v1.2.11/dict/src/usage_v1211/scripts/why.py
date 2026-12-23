r"""why.py <tables> <outputs prefix pn_x\0> <sets> [count] : what decides against the right text in the sentences still wrong (dev and tx only)"""
import sys, os, subprocess, functools
N = os.path.dirname(os.path.abspath(__file__)); V = r"D:\自作ソフト\Addy IME\開発中バージョン\v1.2.10"; sys.path.insert(0, V + r"\tools\sim")
from score import norm as n0
norm = functools.lru_cache(None)(n0); tab, F, sets = sys.argv[1:4]; most = int(sys.argv[4]) if len(sys.argv) > 4 else 1000; assert "d13" not in sets
import rankdata
for s in sets.split(","):
    R = []
    for l in open(F + f"_{s}.tsv", encoding="utf-8"):
        c = l.rstrip("\n").split("\t")
        if norm(c[3]) not in {norm(e) for e in c[2].split(" || ")}: R.append(f"{c[1]}\t{c[3]}\t{c[2].split(' || ')[0]}\n")
    open(N + r"\ur\why_in.tsv", "w", encoding="utf-8", newline="\n").writelines(R[:most])
    subprocess.run([N + r"\why.exe", rankdata.table(tab, s), N + r"\ur\why_in.tsv", N + r"\ur\why_out.txt"]); print(open(N + r"\ur\why_out.txt", encoding="utf-8").read())
