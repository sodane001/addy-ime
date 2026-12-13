# -*- coding: utf-8 -*-
"""Extra check for my own lines: the kanji of Bs must cover exactly Br in some dictionary word."""
import bisect
import glob
import os
import sys

MOZC = sys.argv[1]
by = {}
for p in sorted(glob.glob(os.path.join(MOZC, "dictionary0*.txt"))):
    with open(p, encoding="utf-8") as f:
        for line in f:
            c = line.rstrip("\n").split("\t")
            if len(c) >= 5:
                by.setdefault(c[0], set()).add(c[4])
readings = sorted(by)
seen = set()
out = []
for path in sys.argv[3:]:
    with open(path, encoding="utf-8") as f:
        for line in f:
            if line.startswith("#") or not line.strip():
                continue
            c = line.rstrip("\n").split("\t")
            ar, a_s, br, bs = c[:4]
            d = c[5] if len(c) > 5 else "AB"
            if bs == br or (br, bs) in seen:
                continue
            seen.add((br, bs))
            ok = False
            i = bisect.bisect_left(readings, br)
            while i < len(readings) and readings[i].startswith(br):
                tail = readings[i][len(br):]
                if bs + tail in by[readings[i]]:
                    ok = True
                    break
                i += 1
            if not ok:
                out.append(f"{ar}\t{a_s}\t{br}\t{bs}\t{d}")
with open(sys.argv[2], "w", encoding="utf-8") as f:
    f.write("\n".join(out) + "\n")
    f.write(f"{len(out)} suspicious of {len(seen)} pairs\n")
