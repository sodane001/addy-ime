"""Merge trending_add_v120pre13.tsv into src/ime_core/TrendingDict.h (kTable), keeping UTF-16 sort order.
usage: python -I merge_trending_v120pre13.py <TrendingDict.h> <additions.tsv>
Existing keys are never overwritten (reported as skipped).
"""
import re, sys

hdr_path, tsv_path = sys.argv[1], sys.argv[2]
src = open(hdr_path, encoding="utf-8").read()
begin_marker = "inline constexpr TrendingEntry kTable[] = {\n"
b = src.index(begin_marker) + len(begin_marker)
e = src.index("\n};\n", b)
body = src[b:e]

entry_re = re.compile(r'\{ L"((?:[^"\\]|\\.)*)", L"((?:[^"\\]|\\.)*)", L"((?:[^"\\]|\\.)*)", (true|false) \},')
entries = {}
for line in body.splitlines():
    line = line.strip()
    if not line:
        continue
    m = entry_re.fullmatch(line)
    assert m, f"unparsed line: {line}"
    k, p, s, a = m.groups()
    assert k not in entries, f"duplicate existing key {k}"
    entries[k] = (p, s, a == "true")
before = len(entries)

added, skipped = [], []
for raw in open(tsv_path, encoding="utf-8"):
    raw = raw.rstrip("\r\n")
    if not raw or raw.startswith("#"):
        continue
    cols = raw.split("\t")
    assert len(cols) == 4, f"bad row: {raw!r}"
    k, p, s, a = cols
    assert k and p and a in ("0", "1"), raw
    for t in (k, p, s):
        assert '"' not in t and "\\" not in t, raw
    if k in entries:
        skipped.append(k)
        continue
    entries[k] = (p, s, a == "1")
    added.append(k)

for k in entries:
    assert all(ord(c) < 0x10000 for c in k), k  # Python str order == UTF-16 order for BMP-only keys
keys = sorted(entries)
lines = [f'    {{ L"{k}", L"{entries[k][0]}", L"{entries[k][1]}", {"true" if entries[k][2] else "false"} }},' for k in keys]
new_body = "\n".join(lines)
src = src[:b] + new_body + src[e:]
src = re.sub(r"// \d+ curated buzzwords", f"// {len(keys)} curated buzzwords", src, count=1)
open(hdr_path, "w", encoding="utf-8", newline="").write(src)
print(f"before={before} added={len(added)} skipped(existing)={len(skipped)} total={len(keys)}")
if skipped:
    print("skipped:", " ".join(skipped))
