r"""mkunits.py <out.tsv> [--assoc file ...] [--text file or pattern ...] : the content words of every sentence of the table's sources (sets, usage texts) and of the words of the lists (reader3.exe)"""
import sys, os, glob, subprocess, time
from multiprocessing.pool import ThreadPool
import build_use as B
from mkt import N, V, U
ALL = "d2,d3,d4,d5,d6,d7,d8,d9,d10,d11,full1,full2,full3".split(",")


def main(a):
    out = a.pop(0); texts = [U + rf"\text\{k}*.txt" for k in "tnuvw"]; assoc = []; t0 = time.time()
    while a:
        x = a.pop(0); to = assoc if x == "--assoc" else texts
        while a and not a[0].startswith("--"): to.append(a.pop(0))
    want = {}
    for t in B.sentences(ALL, texts): want[t] = 1
    n = len(want)
    for f in assoc:
        for l in open(f, encoding="utf-8"):
            h, c = l.rstrip("\n").split("\t")[:2]; want[h] = 1
            for w in c.split(): want[w] = 1
    w = list(want); k = 14
    def job(i):
        f = f"{out}.{i}"
        with open(f + ".txt", "w", encoding="utf-8", newline="\n") as o: o.writelines(t + "\n" for t in w[i::k])
        r = subprocess.run([N + r"\reader3.exe", V + r"\dict", f + ".txt", f], stdout=subprocess.PIPE, creationflags=0x4000)
        assert r.returncode == 0, r
        s = open(f, encoding="utf-8").read(); os.remove(f); os.remove(f + ".txt"); return s
    with ThreadPool(k) as p: parts = p.map(job, range(k))
    with open(out, "w", encoding="utf-8", newline="\n") as o: o.writelines(parts)
    print(n, "sentences,", len(w) - n, "words of lists,", sum(s.count("\n") for s in parts), "lines", f"{time.time() - t0:.0f} s")


if __name__ == "__main__": main(sys.argv[1:])
