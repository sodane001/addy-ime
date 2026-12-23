r"""mklids.py : RankLids.inc, one number per part of speech (id.def): bits 0-4 kind (index into kKinds), 5-6 letters to cut for the stem (3 = 来), 7-11 class of a verb (index into kClasses)"""
import os, sys
N = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, N)
import wunits
from pt import CORE
KINDS = "unvjsPTRCSNAXpxyzmocdi"
CLASSES = "?一来文形五カガサタナバマラワハア"
POS = {"助詞": "p", "助動詞": "x", "動詞": "y", "形容詞": "z", "記号": "m", "名詞": "o", "接続詞": "c", "連体詞": "d", "感動詞": "i"}
out = []; n = max(wunits.IDS) + 1
for lid in range(n):
    if lid not in wunits.IDS: out.append(0); continue
    k = wunits.info(lid); f = wunits.IDS[lid]; cut = cl = 0
    if k:
        t, c, x = k
        if t in "vj":
            cut = 3 if c == -1 else c
            y = {"一": "一", "カ": "来", "文": "文", "形": "形", "五": "五"}.get(x) if len(x) == 1 else x[1]
            cl = CLASSES.index(y)
    else: t = POS.get(f[0], "u")
    out.append(KINDS.index(t) | cut << 5 | cl << 7)
with open(CORE + r"\RankLids.inc", "w", encoding="utf-8", newline="\n") as o:
    o.write("// made from dict\\src\\mozc_oss\\id.def by dict\\src\\usage_v1211\\mklids.py: one number per part of speech, see RankModel.h\n")
    for i in range(0, n, 24): o.write(",".join(map(str, out[i:i + 24])) + ",\n")
print(n, "parts of speech; classes used:", "".join(sorted({CLASSES[x >> 7] for x in out})), "kinds used:", "".join(sorted({KINDS[x & 31] for x in out})))
