r"""rankdata.py <tables> <out folder> [sets] [--exe nbest12.exe] : the renderings of every sentence with their features, made with the table that lacks the sentence's own set, and which are right
<out>\<set>.bin (nbest12), <set>.ok: per sentence  <text now is right><TAB><0/1 of every rendering>"""
import sys, os, subprocess, time, functools
from multiprocessing import Pool
N = os.path.dirname(os.path.abspath(__file__)); V = r"D:\自作ソフト\Addy IME\開発中バージョン\v1.2.10"
sys.path.insert(0, V + r"\tools\sim")
from score import norm as n0
norm = functools.lru_cache(None)(n0)
IN = dict(d2="input5", d3="input7", d4="input9", d5="input11", d6="input13", d7="input15", d8="input17", d9="input18", d10="input19", d11="input20", d12="input22", p2="input_blind_p2")
SETS = ["d12", "p2", "d13"] + [f"d{i}" for i in range(2, 12)] + [f"f{j}" for j in range(10)]


def base(s):
    """the set a set of pieces was cut from (g3 -> f3, hd5 -> d5)"""
    return s if s[0] not in "ghanw" else s[1:] if s[1:2] in ("d", "p") else "f" + s[1:]


def source(s):
    if s == "md": return N + r"\md\f0.tsv"
    if s[0] in "ghanwt": return os.environ["TXDIR"] + rf"\{s}.tsv"
    if s == "d13": return V.replace("v1.2.10", "v1.2.11") + r"\tools\sim\input24.tsv"
    if s[0] in "fg": return os.environ.get("TXDIR", N + r"\tx") + rf"\{s}.tsv"
    return V + rf"\tools\sim\{IN[s]}.tsv"


def table(tab, s):
    s = base(s); return tab + "\\" + ("ship" if s in ("d12", "p2", "d13", "md") or s[0] == "t" else "k" + s[1:] if s[0] == "f" else s)


def job(a):
    tab, out, s, exe = a
    r = subprocess.run([exe, table(tab, s), source(s), f"{out}\\{s}"], stdout=subprocess.PIPE, stderr=subprocess.PIPE, creationflags=0x4000)
    if r.returncode: return f"{s}: exit {r.returncode} {r.stdout[:200]} {r.stderr[:200]}"
    n = right = oracle = 0
    with open(f"{out}\\{s}.ok", "w", newline="\n") as o:
        cur = None
        def put():
            if cur is not None: o.write(f"{int(cur[1])}\t{cur[2]}\n")
        for l in open(f"{out}\\{s}.tsv", encoding="utf-8"):
            c = l.rstrip("\n").split("\t")
            if c[0] == "S":
                put(); exp = {norm(e) for e in c[2].split(" || ")}; cur = [exp, norm(c[3]) in exp, ""]; n += 1; right += cur[1]
            else: cur[2] += "1" if norm(c[1]) in cur[0] else "0"
        put()
    return f"{s} {n} {right}"


if __name__ == "__main__":
    a = sys.argv[1:]; exe = N + r"\nbest12.exe"
    if "--exe" in a: i = a.index("--exe"); exe = a[i + 1]; del a[i:i + 2]
    tab, out = a[:2]; sets = a[2].split(",") if len(a) > 2 else SETS; os.makedirs(out, exist_ok=True); t0 = time.time()
    with Pool(12) as p: print(" | ".join(p.imap_unordered(job, [(tab, out, s, exe) for s in sorted(sets, key=lambda s: s[0] != "f")])))
    print(f"{time.time() - t0:.0f} s, {sum(os.path.getsize(out + chr(92) + f) for f in os.listdir(out) if f.endswith('.bin')) / 1e6:.0f} MB")
