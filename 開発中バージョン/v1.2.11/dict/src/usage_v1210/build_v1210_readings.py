r"""Addy IME v1.2.10: rare_readings.tsv, how rare a reading is for a spelling (third section of addy_use.bin; Dictionary.h RareWord).

usage: python -I -X utf8 build_v1210_readings.py <folder with units_d2.txt ... units_d11.txt, units_full1.txt ... units_full3.txt> [out.tsv]
       (the units files: tools\clause\clause.py prepare d2,...,d11,full1,full2,full3)
One row per spelling and reading: -500 ln P(reading | spelling), P = (times read so in the tuning sets + K * the word model's
share) / (times the spelling occurs + K). The word model alone is not enough: it has 後 (あと) as a rare reading.
"""
import collections, math, os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import statbin

SIM = os.path.normpath(os.path.join(HERE, "..", "..", "..", "tools", "sim"))
K = 3.0
LEAST, DEAREST, LONGEST = 150, 9000, 6  # smaller values are left out; words of a higher cost or longer spelling too
FILES = {f"d{n}": None for n in range(2, 12)}
FILES.update(full1="input", full2="input2", full3="input3")  # (their holdout* sentences are left out)


def kanji(s):
    return any("\u4e00" <= c <= "\u9fff" or c == "\u3005" for c in s)


def main(work, out):
    seen = collections.defaultdict(collections.Counter)
    for name, src in FILES.items():
        lines = open(os.path.join(work, f"units_{name}.txt"), encoding="utf-8").read().split("\n")
        rows = [l.split("\t") for l in open(os.path.join(SIM, src + ".tsv"), encoding="utf-8")] if src else None
        for i, l in enumerate(lines):
            if rows and (i >= len(rows) or (len(rows[i]) > 3 and rows[i][3].startswith("holdout"))): continue
            for clause in l.split("\t"):
                for w in clause.split("|")[3:]:
                    a = w.split(",")
                    if len(a) == 3 and kanji(a[1]): seen[a[1]][a[0]] += 1
    share, cost = collections.defaultdict(lambda: collections.defaultdict(float)), {}
    for r, words in statbin.load().items():
        for s, lid, rid, c, g in words:
            if kanji(s) and len(s) <= LONGEST:
                share[s][r] += math.exp(-c / 500)
                cost[r, s] = min(c, cost.get((r, s), 99999))
    n = 0
    with open(out, "w", encoding="utf-8", newline="\n") as f:
        for s, m in share.items():
            if len(m) < 2: continue
            total, times = sum(m.values()), sum(seen[s].values())
            for r, p in m.items():
                rare = round(-500 * math.log((seen[s][r] + K * p / total) / (times + K)))
                if rare >= LEAST and cost[r, s] <= DEAREST:
                    f.write(f"{s}\t{r}\t{rare}\n")
                    n += 1
    print(n, "rows")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, "rare_readings.tsv"))
