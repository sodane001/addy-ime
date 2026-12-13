"""Read-only: byte-level format check of verbs_40..51 (no BOM, LF only, 4-6 TAB fields) + line counts."""
import glob
import os
import re

SRC = r"D:\自作ソフト\Addy IME\開発中バージョン\v1.2.1\dict\src"
MINE = re.compile(r"colloc_v121_verbs_(4\d|5[01])\.tsv$")
total = 0
for p in sorted(glob.glob(os.path.join(SRC, "colloc_v121_verbs_*.tsv"))):
    if not MINE.search(p):
        continue
    b = open(p, "rb").read()
    txt = b.decode("utf-8")
    data = [x for x in txt.split("\n") if x and not x.startswith("#")]
    bad = [x for x in data if not 4 <= len(x.split("\t")) <= 6]
    total += len(data)
    print(os.path.basename(p), len(data), "lines", "BOM" if b.startswith(b"\xef\xbb\xbf") else "noBOM",
          "CR!" if b"\r" in b else "LF", "badfields=%d" % len(bad))
print("total", total)
