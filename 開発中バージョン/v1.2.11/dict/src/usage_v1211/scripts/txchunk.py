r"""txchunk.py <folds folder> : pieces of sentences as they are typed, for training and testing the ranker
  g<j>.tsv   : a piece whose text before is not known (after a name in Latin letters, a click elsewhere): it may begin with a particle (で開く) and may stop before the sentence ends
  h<j>.tsv   : one to three clauses typed after the clauses before them; columns 5, 6 = their texts and readings, \x1f between them
  from the folds f<j> of the usage texts; gd<i> / hd<i>, gp2 / hp2 from the tuning and evaluation sets (counts only for d13)"""
import sys, os, re, random, subprocess, zlib
from multiprocessing.pool import ThreadPool
from txprep import FIX, HIRE, OKCH
from mkt import N, V, V11
import rankdata
sys.path.insert(0, V + r"\tools\sim")
from kana2romaji import conv
O = sys.argv[1]
PART = set("は が を に で の と も から まで より へ や など だけ では には とは でも".split())
FUNC = PART | set("しか ば て た だ です ます まし ませ ん ない なく なかっ う よう れる られる れ られ せる させる せ させ たい たく そう ので のに けれど けど し ながら たり だり なら か ね よ な ぞ わ さ って とか ほど くらい ぐらい ずつ こそ さえ すら ばかり のみ へは からは までは にも とも 、 。 ？ ！".split())
KJ = re.compile("[一-鿿々ァ-ヺ]")


def words(texts):
    """the reader's words of every text: [(spelling, reading)] or None"""
    k = 14; out = [None] * len(texts)
    def job(i):
        p = O + rf"\rc{i}"; open(p + ".txt", "w", encoding="utf-8", newline="\n").writelines(t + "\n" for t in texts[i::k])
        assert subprocess.run([N + r"\reader.exe", V11 + r"\dict", p + ".txt", p + ".tsv"], stdout=subprocess.PIPE, creationflags=0x4000).returncode == 0
        s = [l.rstrip("\n").split("\t") for l in open(p + ".tsv", encoding="utf-8")]; os.remove(p + ".txt"); os.remove(p + ".tsv"); r = []
        for c in s:
            if len(c) < 4 or not c[1]: r.append(None); continue
            w = c[3]
            for a, b in FIX: w = w.replace(a, b)
            w = HIRE.sub(r"\1/いれ", w); r.append([tuple(y.rsplit("/", 1)) for y in w.split(" ") if y])
        return r
    with ThreadPool(k) as p:
        for i, r in enumerate(p.map(job, range(k))): out[i::k] = r
    return out


def pieces(w, rnd):
    """-> (kind, text, reading, left text, left reading) or None"""
    n = len(w); start = [i for i in range(1, n) if KJ.search(w[i][0]) and (w[i - 1][0] in FUNC or w[i - 1][0][-1] in "てでにはがをとも、")]
    part = [i for i in range(1, n - 1) if w[i][0] in PART and KJ.match(w[i - 1][0][-1])]
    txt = lambda a, b: "".join(x[0] for x in w[a:b]); rd = lambda a, b: "".join(x[1] for x in w[a:b])
    res = []; cut = lambda s: s.rstrip("、")
    def add(k, a, b, lt="", lr=""):
        t, r = txt(a, b), rd(a, b)
        while t.endswith(("、", "。")) and r.endswith(("、", "。")): t, r = t[:-1], r[:-1]
        if len(r) >= 4 and re.fullmatch("[ぁ-ゖー、。？！]+", r) and OKCH.fullmatch(t): res.append((k, t, r, lt, lr))
    # g: nothing known before it
    if (part or start) and rnd.random() < 0.7:
        a = rnd.choice(part) if part and (not start or rnd.random() < 0.45) else rnd.choice(start) if rnd.random() < 0.6 else 0
        ends = [i for i in start if i > a + 1] + [n]; b = n if rnd.random() < 0.5 and a else rnd.choice(ends)
        if a or b < n: add("g", a, b)
    # h: clause by clause
    if start and rnd.random() < 0.7:
        q = rnd.randrange(len(start)); a = start[q]; m = rnd.choice((1, 1, 1, 2, 2, 3)); b = start[q + m] if q + m < len(start) else n; c = [0] + start[:q + 1]
        lt = "\x1f".join(txt(x, y) for x, y in zip(c, c[1:])); lr = "\x1f".join(rd(x, y) for x, y in zip(c, c[1:]))
        if len(rd(a, b)) >= 2:
            t, r = txt(a, b), rd(a, b)
            while t.endswith("、") and r.endswith("、"): t, r = t[:-1], r[:-1]
            if re.fullmatch("[ぁ-ゖー、。？！]+", r) and OKCH.fullmatch(t): res.append(("h", t, r, lt, lr))
    return res


def main():
    for name in [f"f{j}" for j in range(10)] + [f"d{i}" for i in range(2, 14)] + ["p2"]:
        src = O + rf"\{name}.tsv" if name[0] == "f" else rankdata.source(name); rows = [l.rstrip("\n").split("\t") for l in open(src, encoding="utf-8")]
        rows = [c for c in rows if len(c) >= 3 and not (len(c) > 3 and c[3].startswith("holdout"))]; W = words([c[2].split(" || ")[0] for c in rows]); out = {"g": [], "h": []}; same = 0
        kana = (lambda c: c[1])
        for c, w in zip(rows, W):
            if not w or "".join(x[1] for x in w) != kana(c): continue
            same += 1; rnd = random.Random(zlib.crc32(c[2].encode()) + 7)
            for k, t, r, lt, lr in pieces(w, rnd): out[k].append("\t".join([conv(r), r, t, name] + ([lt, lr] if k == "h" else [])) + "\n")
        to = name[1:] if name[0] == "f" else name
        for k in "gh": open(O + rf"\{k}{to}.tsv", "w", encoding="utf-8", newline="\n").writelines(out[k])
        print(name, len(rows), "known words", same, "g", len(out["g"]), "h", len(out["h"]), end=" | ", flush=True)
    print()


if __name__ == "__main__": main()
