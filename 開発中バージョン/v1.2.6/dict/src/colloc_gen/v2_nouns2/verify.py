"""Byte-level check of nouns_12..22 (no BOM, LF only, TAB fields) and a list of the 2-kana Br lines for review."""
import os

SRC = "D:\\自作ソフト\\Addy IME\\開発中バージョン\\v1.2.1\\dict\\src"
short = []
for i in range(12, 23):
    p = os.path.join(SRC, f"colloc_v121_nouns_{i}.tsv")
    if not os.path.exists(p):
        print("missing", i)
        continue
    b = open(p, "rb").read()
    n = 0
    bad = 0
    for line in b.decode("utf-8").split("\n"):
        if not line or line.startswith("#"):
            continue
        n += 1
        c = line.split("\t")
        if not (4 <= len(c) <= 6) or " " in line:
            bad += 1
        if len(c[2]) == 2:
            short.append(f"{c[1]}+{c[2]}>{c[3]}[{c[4] if len(c) > 4 else '*'}]")
    print(f"nouns_{i}: {n} lines, BOM={b[:3] == b'\\xef\\xbb\\xbf'}, CR={b.count(b'\\r')}, bad={bad}, ends_LF={b.endswith(b'\\n')}")
print(len(short), "lines with a 2-kana Br:")
print("  ".join(short))
