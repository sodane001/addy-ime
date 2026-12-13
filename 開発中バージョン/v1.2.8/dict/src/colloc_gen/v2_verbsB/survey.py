"""Survey what the existing table already holds for the readings of part B (read-only)."""
import glob
import os
import re
import sys

SRC = r"D:\自作ソフト\Addy IME\開発中バージョン\v1.2.1\dict\src"
MINE = re.compile(r"colloc_v121_verbs_(4\d|5[01])\.tsv$")
STEMS = ["みる", "みた", "みて", "みま", "みな", "みら", "みよ", "みれ", "みせ", "みに", "みえ",
         "ひい", "ひき", "ひく", "ひか", "ひけ", "ひこ", "はか", "はな", "はっ", "はる", "はり", "はら", "はれ", "はろ",
         "はや", "ふい", "ふく", "ふき", "ふか", "ふけ", "ふこ", "ふっ", "ふる", "ふり", "ふら", "ふれ", "ふろ",
         "もっ", "もつ", "もち", "もた", "もて", "もと", "やい", "やく", "やき", "やか", "やけ", "やこ", "やぶ",
         "よん", "よむ", "よみ", "よま", "よめ", "よも", "よぶ", "よび", "よば", "よべ", "よぼ", "わかれ",
         "わい", "わく", "わき", "わか", "わけ", "わこ", "はえ", "はい", "はく", "はき", "はけ", "はこ", "はじめ",
         "まい", "まく", "まき", "まか", "まけ", "まこ", "まざ", "まじ", "まぜ", "まわ", "やさし", "やわらか", "わずら"]
groups = {}
total = 0
for p in sorted(glob.glob(os.path.join(SRC, "colloc_v121_*.tsv"))):
    if MINE.search(p):
        continue
    with open(p, encoding="utf-8") as f:
        for line in f:
            line = line.rstrip("\r\n")
            if not line.strip() or line.startswith("#"):
                continue
            c = line.split("\t")
            if len(c) < 4:
                continue
            total += 1
            ar, a_s, br, bs = c[:4]
            if any(br.startswith(s) for s in STEMS):
                parts = c[4] if len(c) > 4 else ""
                groups.setdefault((br, bs), []).append(f"{a_s}[{parts}]" if parts else a_s)
print("total existing lines", total)
only = sys.argv[1:] or None
for (br, bs), nouns in sorted(groups.items()):
    if only and not any(br.startswith(o) for o in only):
        continue
    uniq = []
    for n in nouns:
        if n not in uniq:
            uniq.append(n)
    print(f"{br}:{bs} ({len(nouns)}) " + " ".join(uniq[:14]) + (" …" if len(uniq) > 14 else ""))
