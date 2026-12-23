r"""okexact.py <rd folder> <new folder> <training sets> <other sets> : the same renderings, but in the training sets only those that are right letter by letter count as right where there is one
(友だち for 友達, 頂いた for いただいた count as right in the tests; the weights should still learn which spelling the texts use). .bin and .tsv are hard links."""
import sys, os, functools, time
from multiprocessing import Pool
sys.path.insert(0, r"D:\自作ソフト\Addy IME\開発中バージョン\v1.2.10\tools\sim")
from score import norm as n0
norm = functools.lru_cache(200000)(n0)


def job(a):
    src, out, s, exact = a
    for x in (".bin", ".tsv") + (() if exact else (".ok",)):
        t = f"{out}\\{s}{x}"
        if os.path.exists(t): os.remove(t)
        os.link(f"{src}\\{s}{x}", t)
    if not exact: return 0, 0, 0
    n = changed = both = 0
    with open(f"{out}\\{s}.ok", "w", newline="\n") as o:
        cur = None
        def put():
            nonlocal n, changed, both
            if cur is None: return
            n += 1; e, m = "".join(cur[2]), "".join(cur[3])
            if "1" in e: both += 1; changed += e != m
            o.write(f"{int(cur[1])}\t{e if '1' in e else m}\n")
        for l in open(f"{src}\\{s}.tsv", encoding="utf-8"):
            c = l.rstrip("\n").split("\t")
            if c[0] == "S":
                put(); E = c[2].split(" || "); exp = {norm(e) for e in E}; cur = [exp, norm(c[3]) in exp, [], [], set(E)]
            else:
                x = c[1] in cur[4]; cur[2].append("1" if x else "0"); cur[3].append("1" if x or norm(c[1]) in cur[0] else "0")
        put()
    return n, both, changed


if __name__ == "__main__":
    src, out = sys.argv[1:3]; os.makedirs(out, exist_ok=True); t0 = time.time()
    with Pool(14) as p: r = p.map(job, [(src, out, s, True) for s in sys.argv[3].split(",")] + [(src, out, s, False) for s in sys.argv[4].split(",")], chunksize=1)
    print(f"{sum(x[0] for x in r)} sentences and pieces, {sum(x[1] for x in r)} with a rendering that is right letter by letter, {sum(x[2] for x in r)} where others count as right too | {time.time() - t0:.0f} s")
