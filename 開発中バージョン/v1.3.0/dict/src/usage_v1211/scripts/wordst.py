r"""wordst.py <cs.exe> <tables ship> <tag> [tune] [--base tag] [--list n] [--only a,b] : words.py with a table folder and settings; the files are in cl"""
import os, sys, random, subprocess
N = os.path.dirname(os.path.abspath(__file__)); V11 = r"D:\自作ソフト\Addy IME\開発中バージョン\v1.2.11"; os.environ["ADDY_CLAUSE_WORK"] = N + r"\cl"; sys.path.insert(0, V11 + r"\tools\clause"); import words as W
a = sys.argv[1:]; opt = {}
for k in ("--base", "--list", "--only"):
    if k in a: i = a.index(k); opt[k] = a[i + 1]; del a[i:i + 2]
exe, tab, tag = a[:3]; env = dict(os.environ); env.pop("ADDY_TUNE", None)
if len(a) > 3 and a[3]: env["ADDY_TUNE"] = a[3]
lists = opt["--only"].split(",") if "--only" in opt else W.LISTS; W.LISTS = tuple(lists); jobs = []
for name in lists:
    rows = W.rows(name); frames = W.FRAMES if name == "netnames" else W.FRAMES[:1]; k = 6 if name == "dictionary" else 1; L = [f"{x}{r[0]}{y}\tx\t\t\n" for r in rows for x, y in frames]; n = -(-len(L) // k)
    for j in range(k):
        src = N + rf"\cl\words_{name}_{j}.in"; open(src, "w", encoding="utf-8", newline="\n").writelines(L[j * n:(j + 1) * n]); jobs.append((name, j, k, subprocess.Popen([exe, tab, src, N + rf"\cl\words_{tag}_{name}_{j}.tsv", "0"], stdout=subprocess.DEVNULL, env=env)))
for name, j, k, p in jobs: assert p.wait() == 0
for name in lists:
    k = 6 if name == "dictionary" else 1
    with open(N + rf"\cl\words_{tag}_{name}.tsv", "w", encoding="utf-8", newline="\n") as o:
        for j in range(k): o.write(open(N + rf"\cl\words_{tag}_{name}_{j}.tsv", encoding="utf-8").read()); os.remove(N + rf"\cl\words_{tag}_{name}_{j}.tsv")
W.score(opt.get("--base", tag), tag, int(opt.get("--list", 0)))
