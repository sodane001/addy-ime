r"""Addy IME v1.2.10: build addy_use.bin, the usage table (src\ime_core\UsageTable.h): how often strings of 1 to 5 characters
follow one another in everyday sentences written for this project (character n-gram counts, interpolated Kneser-Ney), and
which words stand in one sentence more often than by chance; and how rare a reading is for a spelling.

usage: python -I -X utf8 build_v1210_usage.py <out.bin> --readings rare_readings.tsv [--sets d2,d3,...] [--text file.txt ...] [--order 5]
  --readings : spelling, reading, -500 ln P(reading | spelling), made by build_v1210_readings.py
  --sets : expected texts (first spelling) of tuning sets in tools\sim (holdout* categories of full1-3 are never used)
  --text : plain text files, one sentence per line (# = comment); a name with * = all of them, in alphabetical order
  The shipped table, byte for byte: build.ps1 in this folder.
  --phrases : the same for parts of sentences (税金を引く): nothing is learned about their ends
Never give it an unseen or confirm-only set (d12, p2, c4 - c13): it would know their sentences.
"""
import glob, math, os, re, struct, sys
from array import array
from collections import Counter
from itertools import combinations

HERE = os.path.dirname(os.path.abspath(__file__))
SIM = r"D:\自作ソフト\Addy IME\開発中バージョン\v1.2.10\tools\sim"
IN = dict(d2="input5", d3="input7", d4="input9", d5="input11", d6="input13", d7="input15", d8="input17", d9="input18",
          d10="input19", d11="input20", dn="input_num", full1="input", full2="input2", full3="input3")
M64 = (1 << 64) - 1
CHARS = 6000             # characters a text may use (the share an unknown one gets)
COST, LEAVE = 1 / 16, 1 / 32  # quantisation steps (nats)
LOAD = 0.75
SEEN = 0.1               # added to the times a pair was seen / is expected
PAIR, PAIR_MIN = 1 / 16, 0.3  # quantisation step of a pair's score, the smallest one kept (nats)


def plain(files):
    for t in [x for f in files for x in (sorted(glob.glob(f)) if "*" in f else [f])]:
        for l in open(t, encoding="utf-8-sig"):
            l = l.strip()
            if l and not l.startswith("#"):
                yield l


def sentences(sets, texts):
    for s in sets:
        for l in open(os.path.join(SIM, IN[s] + ".tsv"), encoding="utf-8"):
            r = l.rstrip("\n").split("\t")
            if len(r) >= 3 and not (len(r) > 3 and r[3].startswith("holdout")):
                yield r[2].split(" || ")[0]
    yield from plain(texts)


def discount(counts):
    n = Counter(counts)
    return n[1] / (n[1] + 2 * n[2]) if n[1] else 0.5


class Level:
    """counts of the strings of one length, their contexts (total, kinds of characters that follow) and the discount"""
    def __init__(self, counts):
        self.n = counts
        self.total, self.kinds = Counter(), Counter()
        for g, c in counts.items():
            self.total[g[:-1]] += c
            self.kinds[g[:-1]] += 1
        self.d = discount(counts.values())

    def leave(self, h):
        return self.d * self.kinds[h] / self.total[h] if h in self.total else 1.0

    def p(self, g, low):
        t = self.total.get(g[:-1])
        if not t:
            return low
        return max(self.n.get(g, 0) - self.d, 0.0) / t + self.leave(g[:-1]) * low


def table(lines, order):
    raw = [None] + [Counter() for _ in range(order)]
    for t in lines:
        for k in range(1, order + 1):
            raw[k].update([t[i:i + k] for i in range(len(t) - k + 1)])
    # shorter strings count how many different characters stand in front of them, not how often they occur
    ext = [None] + [Counter(g[1:] for g in raw[k + 1]) for k in range(1, order)]
    top = [None] + [Level(raw[k]) for k in range(1, order + 1)]
    mid = [None] + [Level(ext[k]) for k in range(1, order)]
    low = {}  # P of a shorter string, by string

    def pm(g):
        v = low.get(g)
        if v is None:
            v = low[g] = mid[len(g)].p(g, pm(g[1:]) if len(g) > 1 else 1 / CHARS)
        return v

    out = {}
    for k in range(1, order + 1):
        for g in raw[k]:
            first = k == order or g[0] == "^"  # nothing longer is ever asked for
            p = top[k].p(g, pm(g[1:]) if k > 1 else 1 / CHARS) if first else pm(g)
            lv = top if k + 1 == order or g[0] == "^" else mid
            out[g] = (-math.log(p), -math.log(lv[k + 1].leave(g)) if k < order else 0.0)
    return out, -math.log(mid[1].leave("") / CHARS)


RUN = re.compile("[\u4e00-\u9fa5\u3005]+|[\u30a1-\u30f4\u30fc]{2,}")


UNITS = {}  # --units: text -> its content words (AddyRank::Units), made by reader3.exe


def load_units(files):
    for f in files:
        for l in open(f, encoding="utf-8"):
            c = l.rstrip("\n").split("\t")
            if len(c) > 2: UNITS[c[0]] = c[2].split()


def words_of(t):
    if t not in UNITS: sys.exit("no units for: " + t + " (run reader3.exe again)")
    return UNITS[t]


NUMBERS = False  # --numbers: a counter after a number is a unit of its own (三階 -> 〇階)
NUMERAL = set("〇一二三四五六七八九十百千万何数0123456789０１２３４５６７８９")
COUNTERS, ONE = set("階回件軒個戸本冊枚台匹頭羽杯着足円年月日時分秒週歳才度番点票勝敗連打球塁位級段章節条項課歩周倍割品字文句曲巻話部機隻棟基株袋箱束玉粒滴切皿膳食泊夜晩世組班列行号室名様社校店館園畳坪便通口問席戦車両限期層発人"), set("番方部切杯気段度日人口歩句連周組列行席層口発戦")


def counted(t, p):
    return p > 0 and t[p - 1] in NUMERAL and t[p] in COUNTERS and not (t[p - 1] == "一" and not (p > 1 and t[p - 2] in NUMERAL) and t[p] in ONE)


def units(t):
    """two neighbouring Kanji, a Kanji on its own, a Katakana word; with their place (AddyUsageTable::Units)"""
    out = {}
    for m in RUN.finditer(t):
        r, p = m.group(), m.start()
        if r[0] >= "\u4e00" or r[0] == "\u3005":
            if NUMBERS:
                if counted(t, p): out.setdefault("〇" + r[0], p)
                elif len(r) == 1: out.setdefault(r, p)
                for i in range(len(r) - 1):
                    if counted(t, p + i + 1): out.setdefault("〇" + r[i + 1], p + i + 1)
                    elif not (r[i] in NUMERAL and r[i + 1] in NUMERAL): out.setdefault(r[i:i + 2], p + i)
                continue
            for i in range(max(1, len(r) - 1)): out.setdefault(r[i:i + 2], p + i)
        else:
            out.setdefault(r, p)
    return out


ONE_COUNT = Counter()


def pairs(lines):
    one, two, n = Counter(), Counter(), 0
    for t in lines:
        u = sorted(set(words_of(t)) if UNITS else units(t))
        n += 1
        one.update(u)
        two.update(combinations(u, 2))
    ONE_COUNT.update(one)
    out = {}
    for (a, b), c in two.items():
        v = math.log((c + SEEN) / (one[a] * one[b] / n + SEEN))
        if v >= PAIR_MIN: out[a, b] = v
    return out


def mix(s):
    h = 0xCBF29CE484222325
    b = s.encode("utf-16-le")
    for i in range(0, len(b), 2):
        h = ((h ^ (b[i] | b[i + 1] << 8)) * 0x100000001B3) & M64
    return mix64(h)


def mix64(h):
    h ^= h >> 33
    h = h * 0xFF51AFD7ED558CCD & M64
    h ^= h >> 33
    h = h * 0xC4CEB9FE1A85EC53 & M64
    return h ^ h >> 33


def readings(path):
    """the third section: a 24-bit check value of spelling and reading, the rarity / 16"""
    rows = {}
    for l in open(path, encoding="utf-8"):
        s, r, g = l.rstrip("\n").split("\t")
        q = min(int(g), 4080) + 8 >> 4
        if q: rows[mix64(mix(s) * 3 + mix(r) & M64)] = min(q, 255)
    slots = int(len(rows) / LOAD) + 1024
    ent = array("I", bytes(4 * slots))
    for h, q in rows.items():
        p = ((h & 0xFFFFFFFF) * slots) >> 32
        while ent[p]: p = p + 1 if p + 1 < slots else 0
        ent[p] = (h >> 40 or 1) << 8 | q
    return slots, ent, len(rows)


def vocabulary():
    """the units with Kanji by their text: which kind of word it mostly is (1 noun, 2 verb, 3 adjective) and how often it occurs"""
    best = {}
    for k, c in ONE_COUNT.items():
        if k[0] in "nvj" and re.search("[\u4e00-\u9fff\u3005]", k) and (k[1:] not in best or c > best[k[1:]][0]): best[k[1:]] = (c, k[0])
    slots = int(len(best) / LOAD) + 1024
    ent = array("I", bytes(4 * slots))
    for s, (c, k) in best.items():
        h = mix(s)
        p = ((h & 0xFFFFFFFF) * slots) >> 32
        while ent[p]: p = p + 1 if p + 1 < slots else 0
        ent[p] = (h >> 40 or 1) << 8 | "?nvj".index(k) << 5 | min(31, 1 + int(2 * math.log2(c)))
    return slots, ent, len(best)


def classes(path):
    """the classes of the content words: key -> up to 6 numbers (01-85 what it is about, 101-180 what it is), topics first; entries of 8 bytes"""
    rows = {}
    for l in open(path, encoding="utf-8"):
        k, c = l.rstrip("\n").split("\t")
        rows[mix(k)] = [int(x) for x in c.split(" ")][:6]
    slots = int(len(rows) / LOAD) + 1024
    ent = array("I", bytes(8 * slots))
    for h, c in rows.items():
        c = c + [0] * (6 - len(c))
        p = ((h & 0xFFFFFFFF) * slots) >> 32
        while ent[2 * p]: p = p + 1 if p + 1 < slots else 0
        ent[2 * p] = (h >> 48 or 1) << 16 | c[0] << 8 | c[1]
        ent[2 * p + 1] = c[2] << 24 | c[3] << 16 | c[4] << 8 | c[5]
    return slots, ent, len(rows)


def main(argv):
    out, sets, texts, phrases, order, rare = argv[0], [], [], [], 5, None
    assoc, score, unitfiles = [], 5.0, []
    classfile, classbits = None, 0
    i = 1
    while i < len(argv):
        if argv[i] == "--sets": sets = [x for x in argv[i + 1].split(",") if x]; i += 2
        elif argv[i] == "--order": order = int(argv[i + 1]); i += 2
        elif argv[i] == "--readings": rare = argv[i + 1]; i += 2
        elif argv[i] == "--score": score = float(argv[i + 1]); i += 2
        elif argv[i] == "--numbers": globals()["NUMBERS"] = True; i += 1
        elif argv[i] == "--classes": classfile = argv[i + 1]; i += 2
        elif argv[i] == "--class-bits": classbits = int(argv[i + 1]); i += 2
        elif argv[i] == "--seen": globals()["SEEN"] = float(argv[i + 1]); i += 2
        elif argv[i] in ("--text", "--phrases", "--assoc", "--units"):
            files = texts if argv[i] == "--text" else phrases if argv[i] == "--phrases" else assoc if argv[i] == "--assoc" else unitfiles
            i += 1
            while i < len(argv) and not argv[i].startswith("--"): files.append(argv[i]); i += 1
        else: sys.exit("unknown option " + argv[i])
    if not rare: sys.exit("--readings is missing")
    load_units(unitfiles)
    lines = ["^" + t + "$" for t in sentences(sets, texts)]
    n = len(lines)
    lines += plain(phrases)
    tab, unknown = table(lines, order)
    slots = int(len(tab) / LOAD) + 1024
    ent = array("I", bytes(4 * slots))
    q = lambda v, u: min(255, max(0, int(v / u + 0.5)))
    for g, (cost, leave) in tab.items():
        h = mix(g)
        p = ((h & 0xFFFFFFFF) * slots) >> 32
        while ent[p]: p = p + 1 if p + 1 < slots else 0
        ent[p] = (h >> 32 & 0xFFFF or 1) | q(cost, COST) << 16 | q(leave, LEAVE) << 24
    two = pairs(t[1:-1] for t in lines[:n])
    before = len(two)
    for f in assoc:
        for l in open(f, encoding="utf-8"):
            h, c = l.rstrip("\n").split("\t")[:2]
            a = set(words_of(h)) if UNITS else units(h)
            for w in c.split():
                for x in words_of(w) if UNITS else units(w):
                    for y in a:
                        if x != y and x not in a:
                            k = (min(x, y), max(x, y))
                            two[k] = max(two.get(k, 0.0), score)
    if assoc: print(len(two) - before, "new pairs from the lists,", before, "before", end="  ")
    pslots = int(len(two) / LOAD) + 1024
    pent = array("I", bytes(4 * pslots))
    hashes = {}
    for (a, b), v in two.items():
        for x in (a, b):
            if x not in hashes: hashes[x] = mix(x)
        h = mix64(hashes[a] + hashes[b] & M64)
        p = ((h & 0xFFFFFFFF) * pslots) >> 32
        while pent[p]: p = p + 1 if p + 1 < pslots else 0
        pent[p] = (h >> 40 or 1) << 8 | q(v, PAIR)
    rslots, rent, rn = readings(rare)
    for name, e in (("strings", ent), ("pairs", pent), ("readings", rent)): # UsageTable.h looks through at most 4096 taken entries in a row
        longest = run = 0 # longest run of taken entries
        for x in e:
            run = run + 1 if x else 0
            if run > longest: longest = run
        assert longest < 2048, (name, longest)
        print(f"{name}: longest run {longest}", end="  ")
    uslots, uent, un = vocabulary() if UNITS else (0, array("I"), 0)
    cslots, cent, cn = classes(classfile) if classfile else (0, array("I"), 0)
    with open(out, "wb") as f:
        f.write(struct.pack("<4s4I3f2IfI", b"ADUS", 6 if UNITS else 5 if NUMBERS else 4, order, slots, len(tab), COST, LEAVE, unknown, pslots, len(two), PAIR, rslots))
        if UNITS: f.write(struct.pack("<4I8f4I", uslots, un, 0, 0, 1 / 32, 1.0, 1.0, 1.0, 300.0, 0.0, 0.0, 0.2, cslots, cn, classbits, 0))  # no ranker yet (addrank.py)
        f.write(ent.tobytes())
        f.write(pent.tobytes())
        f.write(rent.tobytes())
        f.write(uent.tobytes())
        f.write(cent.tobytes())
    print(f"{os.path.basename(out)}: {n} sentences, {len(lines) - n} phrases, {sum(map(len, lines))} characters, {len(tab)} strings, {len(two)} pairs, {rn} readings, {un} units, {cn} with classes, {os.path.getsize(out)} bytes")


if __name__ == "__main__":
    main(sys.argv[1:])