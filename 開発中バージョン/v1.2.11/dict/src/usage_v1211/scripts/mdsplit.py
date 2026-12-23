import sys, functools, re
sys.path.insert(0, r"D:\自作ソフト\Addy IME\開発中バージョン\v1.2.10\tools\sim")
from score import norm as n0
norm = functools.lru_cache(None)(n0); import os
N = os.path.dirname(os.path.abspath(__file__)); R = {}
for a in sys.argv[1:]:
    R[a] = [l.rstrip("\n").split("\t") for l in open(N + rf"\md_{a}.tsv", encoding="utf-8")]
P = re.compile("^(は|が|を|に|で|の|と|も|から|まで|より|へ|や|では|には|など|だけ)(?![ぁ-ん]?[ぁ-ん]*、?$)")
for a, L in R.items():
    f = [c for c in L if P.match(c[2])]; g = [c for c in L if not P.match(c[2])]; ok = lambda c: norm(c[3]) in {norm(x) for x in c[2].split(" || ")}
    print(a, "begins with a particle:", sum(map(ok, f)), "of", len(f), "| others:", sum(map(ok, g)), "of", len(g))
