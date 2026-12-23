r"""mdrun.py <in.tsv> <name=sim.exe|dict folder|tune> ... : whole sentences of one file with several versions; differences between neighbouring versions"""
import sys, os, subprocess, functools
N = os.path.dirname(os.path.abspath(__file__)); V = r"D:\自作ソフト\Addy IME\開発中バージョン\v1.2.10"; sys.path.insert(0, V + r"\tools\sim")
from score import norm as n0
norm = functools.lru_cache(None)(n0); f = sys.argv[1]; res = []; show = int(os.environ.get("SHOW", "40"))
for a in sys.argv[2:]:
    name, rest = a.split("=", 1); exe, d, tune = rest.split("|"); out = N + rf"\md_{name}.tsv"; env = dict(os.environ); env.pop("ADDY_TUNE", None)
    if tune: env["ADDY_TUNE"] = tune
    subprocess.run([exe, d, f, out, "0"], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    R = [l.rstrip("\n").split("\t") for l in open(out, encoding="utf-8")]; ok = [norm(c[3]) in {norm(x) for x in c[2].split(" || ")} for c in R]; res.append((name, R, ok)); print(name, sum(ok), "of", len(ok))
for (a, A, x), (b, B, y) in zip(res, res[1:]):
    w = [i for i in range(len(x)) if y[i] and not x[i]]; l = [i for i in range(len(x)) if x[i] and not y[i]]; print(f"{a} -> {b}: +{len(w)} -{len(l)}")
    for t, k in (("lost", l), ("won", w)): print("==", t); [print(f"{A[i][3]}  =>  {B[i][3]}") for i in k[:show]]
