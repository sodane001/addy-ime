r"""mkalone.py <folds folder> : the clauses of every sentence (cut as clause.py cuts them) for the model of clauses typed alone: <folds>\a<j>.tsv, ad<i>.tsv, ap2.tsv (romaji, reading, text, set)
tx: at most two of a sentence, the others all"""
import sys, os, re, random, subprocess, zlib
from multiprocessing.pool import ThreadPool
N = os.path.dirname(os.path.abspath(__file__)); V11 = r"D:\自作ソフト\Addy IME\開発中バージョン\v1.2.11"; O = sys.argv[1]; W = N + r"\cl2"; os.makedirs(W, exist_ok=True)
sys.path.insert(0, V11 + r"\tools\sim"); os.environ["ADDY_CLAUSE_WORK"] = W
from kana2romaji import conv
HERE = f'''import sys; sys.path.insert(0, r"{V11}\\tools\\clause"); import clause
s = sys.argv[1]
if s[0] == "f": clause.FILES[s] = sys.argv[2]
clause.prepare([s])'''
open(W + r"\one.py", "w", encoding="utf-8").write(HERE)
sets = [f"f{j}" for j in range(10)] + [f"d{i}" for i in range(2, 14)] + ["p2"]
def job(s):
    r = subprocess.run([sys.executable, "-X", "utf8", W + r"\one.py", s, O + "\\" + s], capture_output=True, text=True, encoding="utf-8", creationflags=0x4000)
    if r.returncode: return s + " " + r.stderr[-300:]
    rnd = random.Random(zlib.crc32(s.encode())); out = []; group = []
    def put():
        k = group if s[0] != "f" or len(group) <= 2 else rnd.sample(group, 2)
        out.extend(f"{conv(c[0])}\t{c[0]}\t{c[1]}\t{s}\n" for c in k if len(c[0]) >= 2 and re.fullmatch("[ぁ-ゖー]+", c[0]))
    for l in open(W + rf"\left_{s}.tsv", encoding="utf-8"):
        c = l.rstrip("\n").split("\t")
        if group and not (len(c) > 2 and c[2]): put(); group.clear()
        group.append(c)
    put(); to = s[1:] if s[0] == "f" else s; open(O + rf"\a{to}.tsv", "w", encoding="utf-8", newline="\n").writelines(out); return f"{s} {len(out)}"
with ThreadPool(12) as p: print(" | ".join(p.map(job, sets)))
