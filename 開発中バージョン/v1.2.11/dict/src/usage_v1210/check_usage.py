"""Format check of a usage-text file (one sentence per line). usage: python -I -X utf8 check_usage.py <file>"""
import re, sys, collections
raw = open(sys.argv[1], "rb").read()
problems = []
if raw.startswith(b"\xef\xbb\xbf"): problems.append("BOM at the start")
if b"\r" in raw: problems.append("CR line ends")
lines = raw.decode("utf-8-sig").split("\n")
ok = re.compile(r"[ぁ-ゖァ-ヺー一-鿿々〆ヶ、！？・「」％]+")
seen = {}
n = 0
heads = collections.Counter(); tails = collections.Counter()
for i, l in enumerate(lines, 1):
    l = l.rstrip("\r")
    if not l or l.startswith("#"): continue
    n += 1
    if not ok.fullmatch(l): problems.append(f"line {i}: character not allowed: {l}")
    elif not 5 <= len(l) <= 60: problems.append(f"line {i}: length {len(l)}: {l}")
    elif not re.search(r"[一-鿿]", l): problems.append(f"line {i}: no Kanji: {l}")
    if l in seen: problems.append(f"line {i}: same as line {seen[l]}: {l}")
    seen[l] = i; heads[l[:5]] += 1; tails[l[-6:]] += 1
for p in problems[:60]: print(p)
print("most frequent beginnings:", [x for x in heads.most_common(6) if x[1] > 5], " endings:", [x for x in tails.most_common(6) if x[1] > 12])
print(f"lines={n} problems={len(problems)}")