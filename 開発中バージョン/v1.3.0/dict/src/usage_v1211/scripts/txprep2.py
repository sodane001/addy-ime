r"""txprep2.py <out folder> <more texts ...> : like txprep.py for the older texts and the new ones: tx\f<k>.tsv = romaji, reading, text, file; tx\t<k>.txt = every sentence outside fold k.
The older texts fall into the same folds as before (neighbouring lines of a file)."""
import sys, os, re, glob, subprocess, time
from multiprocessing.pool import ThreadPool
from txprep import FIX, HIRE, OKCH, FOLDS
from mkt import N, V, V11, U
sys.path.insert(0, V + r"\tools\sim")
from kana2romaji import conv


def main(a):
    O = a.pop(0); os.makedirs(O, exist_ok=True); t0 = time.time(); rows = []; seen = set()
    files = [f for k in "tnuvw" for f in sorted(glob.glob(U + rf"\text\{k}*.txt"))] + [f for p in a for f in sorted(glob.glob(p))]
    for f in files:
        l = [x.strip() for x in open(f, encoding="utf-8-sig")]; l = [x for x in l if x and not x.startswith("#")]
        for i, x in enumerate(l):
            if x in seen and f not in files[:132]: continue
            seen.add(x); rows.append((os.path.basename(f), i * FOLDS // len(l), x))
    k = 14
    def job(i):
        p = O + rf"\r{i}"
        with open(p + ".txt", "w", encoding="utf-8", newline="\n") as o: o.writelines(r[2] + "\n" for r in rows[i::k])
        assert subprocess.run([N + r"\reader.exe", V11 + r"\dict", p + ".txt", p + ".tsv"], stdout=subprocess.PIPE, creationflags=0x4000).returncode == 0
        s = [l.rstrip("\n").split("\t") for l in open(p + ".tsv", encoding="utf-8")]; os.remove(p + ".txt"); os.remove(p + ".tsv"); return s
    rd = [None] * len(rows)
    with ThreadPool(k) as p:
        for i, s in enumerate(p.map(job, range(k))): rd[i::k] = s
    out = [[] for _ in range(FOLDS)]; train = [[] for _ in range(FOLDS)]; drop = 0
    for (f, k, x), c in zip(rows, rd):
        assert c[0] == x, (c[0], x)
        for j in range(FOLDS):
            if j != k: train[j].append(x)
        if not c[1] or not OKCH.fullmatch(x): drop += 1; continue
        w = c[3]
        for p, q in FIX: w = w.replace(p, q)
        w = HIRE.sub(r"\1/いれ", w); r = "".join(y.rsplit("/", 1)[1] for y in w.split(" ") if y)
        if not re.fullmatch(r"[\u3041-\u3096ー、。？！]+", r): drop += 1; continue
        out[k].append(f"{conv(r)}\t{r}\t{x}\t{f}\n")
    for j in range(FOLDS):
        with open(O + rf"\f{j}.tsv", "w", encoding="utf-8", newline="\n") as o: o.writelines(out[j])
        with open(O + rf"\t{j}.txt", "w", encoding="utf-8", newline="\n") as o: o.write("\n".join(train[j]) + "\n")
    print(len(rows), "sentences,", drop, "left out,", [len(x) for x in out], f"{time.time() - t0:.0f} s")


if __name__ == "__main__": main(sys.argv[1:])
