"""checkcat.py <words_kN.txt> <cat_kN.txt> : same words in the same order, valid numbers"""
import sys, collections
W = [l.rstrip("\n") for l in open(sys.argv[1], encoding="utf-8")]
raw = open(sys.argv[2], "rb").read()
bad = []
if raw[:3] == b"\xef\xbb\xbf": bad.append("BOM がある")
L = raw.decode("utf-8-sig").replace("\r\n", "\n").rstrip("\n").split("\n")
C = collections.Counter(); none = 0; i = 0
for n, l in enumerate(L, 1):
    c = l.split("\t")
    if i >= len(W): bad.append(f"{n} 行目：一覧より行が多い: {l}"); break
    if c[0] != W[i]:
        j = W.index(c[0]) if c[0] in W else -1
        bad.append(f"{n} 行目：一覧の {i + 1} 番は「{W[i]}」なのに「{c[0]}」" + (f"（一覧では {j + 1} 番）" if j >= 0 else "（一覧にない）"))
        if j > i: i = j
        else: break
    i += 1
    if len(c) != 2: bad.append(f"{n} 行目：タブが {len(c) - 1} 個: {l}"); continue
    if c[1].strip() == "-": none += 1; continue
    t = c[1].split(" ")
    for x in t:
        if not (x.isdigit() and (len(x) == 2 and 1 <= int(x) <= 85 or len(x) == 3 and (101 <= int(x) <= 135 or 141 <= int(x) <= 167 or 171 <= int(x) <= 180))): bad.append(f"{n} 行目：番号がおかしい「{x}」: {l}")
        else: C[x] += 1
    if sum(len(x) == 2 for x in t) > 4 or sum(len(x) == 3 for x in t) > 3: bad.append(f"{n} 行目：番号が多すぎる: {l}")
    if not any(len(x) == 3 for x in t): bad.append(f"{n} 行目：種類（3 けた）がない: {l}")
if i < len(W): bad.append(f"まだ {len(W) - i} 語残っている（次は {i + 1} 番「{W[i]}」）")
for b in bad[:25]: print(b)
print(f"{len(L)} 行、番号なし {none}、よく使った番号 {C.most_common(12)}")
print(f"problems={len(bad)}")
