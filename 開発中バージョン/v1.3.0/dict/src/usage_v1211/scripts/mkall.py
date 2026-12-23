r"""mkall.py <folder> [--lists file ...] [--score x] [--no-phrases] [--no-assoc] [--groups dev,loso,tx] [other options of build_use.py]
Usage tables for experiments: <folder>\ship (everything; for the dev sets), <folder>\d2 ... d11 (without that set), <folder>\k0 ... k9 (without that tenth of the texts).
--lists: association lists (reading, word, phrases, related words)."""
import sys, os, subprocess, time, glob, re
from mkt import N, V, U, link
ALL = "d2,d3,d4,d5,d6,d7,d8,d9,d10,d11,full1,full2,full3".split(",")


def split_lists(files, out):
    """-> assoc.tsv (word, related words) and phr.txt (phrases)"""
    a, p = [], []
    for f in files:
        for g in sorted(glob.glob(f)):
            for l in open(g, encoding="utf-8-sig"):
                c = l.rstrip("\r\n").split("\t")
                if len(c) < 4 or l.startswith("#"): continue
                a.append(f"{c[1]}\t{c[3]}\n"); p += [x + "\n" for x in c[2].split("、") if x]
    open(out + r"\assoc.tsv", "w", encoding="utf-8", newline="\n").writelines(a); open(out + r"\phr.txt", "w", encoding="utf-8", newline="\n").writelines(p)
    return len(a), len(p)


def main(a):
    out = a.pop(0); lists = []; extra = []; phr = ass = True; groups = "dev,loso,tx"; score = "5.0"; builder = N + r"\build_use.py"; tx = N + r"\tx"; more = []
    while a:
        x = a.pop(0)
        if x == "--lists":
            while a and not a[0].startswith("--"): lists.append(a.pop(0))
        elif x == "--no-phrases": phr = False
        elif x == "--no-assoc": ass = False
        elif x == "--groups": groups = a.pop(0)
        elif x == "--score": score = a.pop(0)
        elif x == "--builder": builder = a.pop(0)
        elif x == "--more":  # texts beside the usage texts (their folds are in --tx)
            while a and not a[0].startswith("--"): more.append(a.pop(0))
        elif x == "--tx": tx = a.pop(0)  # folder of txprep.py / txprep2.py
        else: extra.append(x)
    os.makedirs(out, exist_ok=True); t0 = time.time()
    if lists:
        print("lists: %d words, %d phrases" % split_lists(lists, out))
        if ass: extra += ["--assoc", out + r"\assoc.tsv", "--score", score]
        if phr: extra += ["--phrases", out + r"\phr.txt"]
    texts = [U + rf"\text\{k}*.txt" for k in "tnuvw"] + more; jobs = []; g = groups.split(",")
    if "dev" in g: jobs.append(("ship", ["--sets", ",".join(ALL), "--text"] + texts))
    if "loso" in g: jobs += [(s, ["--sets", ",".join(x for x in ALL if x != s), "--text"] + texts) for s in ALL[:10]]
    if "tx" in g: jobs += [(f"k{j}", ["--sets", ",".join(ALL), "--text", tx + rf"\t{j}.txt"]) for j in range(10)]
    run = []; bad = []
    def alive(): return [r for r in run if r[1].poll() is None]
    for name, opt in jobs:
        while len(alive()) >= int(os.environ.get("MKPAR", "11")): time.sleep(0.2)
        d = f"{out}\\{name}"; link(d); log = open(d + r"\build.txt", "w")
        run.append((name, subprocess.Popen([sys.executable, "-I", "-X", "utf8", builder, d + r"\addy_use.bin", "--readings", U + r"\rare_readings.tsv"] + opt + extra, stdout=log, stderr=subprocess.STDOUT, creationflags=0x4000)))
    for name, p in run:
        if p.wait(): bad.append(name); print("FAILED", name, open(f"{out}\\{name}\\build.txt").read()[-800:])
    print(open(f"{out}\\{jobs[0][0]}\\build.txt").read().strip()[-230:], f"| {time.time() - t0:.0f} s", "bad:" + ",".join(bad) if bad else "")


if __name__ == "__main__": main(sys.argv[1:])
