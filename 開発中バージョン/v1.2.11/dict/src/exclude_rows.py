# -*- coding: utf-8 -*-
"""Addy IME v1.2.3: add rows of colloc_v123_*.tsv to colloc_exclude_v123.txt.

    python -I -X utf8 exclude_rows.py "<reason>" <field>=<regex> [<field>=<regex> ...]

field = ar | as | br | bs (the four columns of a row). Every row of every colloc_v123_*.tsv whose columns match all
the given regular expressions (re.fullmatch) is appended to the exclude list with the reason, unless it is already
there. build_v123_colloc.py then skips those rows. Prints what it added.

    python -I -X utf8 exclude_rows.py "亘る はかな書き" br=わたる bs=亘る
"""
import glob
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
EXCLUDE = os.path.join(HERE, "colloc_exclude_v123.txt")
FIELDS = {"ar": 0, "as": 1, "br": 2, "bs": 3}


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 2
    reason = sys.argv[1]
    conds = []
    for a in sys.argv[2:]:
        k, _, v = a.partition("=")
        if k not in FIELDS or not v:
            print("bad condition:", a)
            return 2
        conds.append((FIELDS[k], re.compile(v)))
    have = set()
    if os.path.exists(EXCLUDE):
        with open(EXCLUDE, encoding="utf-8-sig") as f:
            for line in f:
                c = line.rstrip("\r\n").split("\t")
                if len(c) >= 4 and not c[0].startswith("#"):
                    have.add(tuple(x.strip() for x in c[:4]))
    added = []
    for path in sorted(glob.glob(os.path.join(HERE, "colloc_v123_*.tsv"))):
        with open(path, encoding="utf-8-sig") as f:
            for line in f:
                line = line.rstrip("\r\n")
                if not line.strip() or line.lstrip().startswith("#"):
                    continue
                c = [x.strip() for x in line.split("\t")]
                if len(c) < 4:
                    continue
                key = tuple(c[:4])
                if key in have or not all(rx.fullmatch(c[i]) for i, rx in conds):
                    continue
                have.add(key)
                added.append((key, os.path.basename(path)))
    with open(EXCLUDE, "a", encoding="utf-8", newline="\n") as f:
        for key, _src in added:
            f.write("\t".join(key) + "\t# " + reason + "\n")
    for key, src in added:
        print("excluded", " ".join(key), "(" + src + ")")
    print(len(added), "rows added to", os.path.basename(EXCLUDE))
    return 0


if __name__ == "__main__":
    sys.exit(main())
