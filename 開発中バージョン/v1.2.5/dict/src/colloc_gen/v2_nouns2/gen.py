"""nouns2: expand dsl/*.txt into colloc_v121_nouns_12.tsv .. colloc_v121_nouns_22.tsv (writes ONLY those names).

    python -I -X utf8 gen.py scan      existing coverage of the planned readings
    python -I -X utf8 gen.py           generate

DSL:
    = title                                                group header
    A <Ar> <As> [p=<particles>] [d=<dir>] : item item ...   homophone FIRST, items are the second word
    B <Br> <Bs> [p=<particles>] [d=<dir>] : item item ...   homophone SECOND, items are the first word
item = reading[/spelling[/particles[/dir]]]   particles comma separated, '-' = none
       @macro[/particles[/dir]]
       v1:たてる/立てる[/particles[/dir]]       ichidan verb, all forms (3+ kana prefixes)
       v5:ねる/練る[/particles[/dir]]           godan verb, all forms (3+ kana prefixes); v5!: / v1!: also 2-kana forms
"""
import bisect
import glob
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = "D:\\自作ソフト\\Addy IME\\開発中バージョン\\v1.2.1\\dict\\src"
MOZC = os.path.normpath(os.path.join(SRC, "..", "..", "..", "v0.8.0", "dict", "mozc"))
FIRST, LAST = 12, 22
MAX_LINES = 560
DEFAULT = ["を", "が", "に", "で", "は", "も", "の", "と", "へ", "から", "まで", "より", "や", ""]
HEADER = ("# Addy IME v1.2.1 collocations: Sino-Japanese homophones (同音異義の漢語) and their partner words, part 2.\n"
          "# Ar<TAB>As<TAB>Br<TAB>Bs[<TAB>particles[<TAB>dir]]\n")

READINGS = ("きかく ていじ ぼうし こうしん とうこう ほけん ほしょう しりょう かんり じてん きじ しこう こうりつ かんじ しょき "
            "かしょ せいか しんせい かいしゅう ほしゅう しゅうかん こうほう たいちょう しょうひ せいちょう たいしょく じっし "
            "じっこう ようじ ようい よち ないぞう はいしゃ ひなん ふよう ふきゅう へいこう れんけい きょうい せっしゅ こうはい "
            "けいたい しゃしょく にっこう").split()

MACROS = {
    "suru": "する した して しま しな され させ しよう すれば せず でき",
    "aru": "ある あり あっ あれ",
    "nai": "ない なか なく なけ",
    "naru": "なる なり なっ なら なれ なろ",
}
GODAN = {"う": "わいっえお", "く": "かきいけこ", "ぐ": "がぎいげご", "す": "さししせそ", "つ": "たちってと",
         "ぬ": "なにんねの", "ぶ": "ばびんべぼ", "む": "まみんめも", "る": "らりっれろ"}


def my_name(i):
    return f"colloc_v121_nouns_{i}.tsv"


MY = {my_name(i) for i in range(FIRST, LAST + 1)}


def is_hira(s):
    return bool(s) and all(("ぁ" <= c <= "ゖ") or c == "ー" for c in s)


def has_hira(s):
    return any("ぁ" <= c <= "ゖ" for c in s)


def later_file(name):
    m = re.match(r"colloc_v121_verbs_(\d+)\.tsv$", name)
    return bool(m) and int(m.group(1)) >= 28


def load_existing():
    rows = []
    for p in sorted(glob.glob(os.path.join(SRC, "colloc_v121_*.tsv"))):
        name = os.path.basename(p)
        if name in MY or later_file(name):
            continue
        with open(p, encoding="utf-8") as f:
            for no, line in enumerate(f, 1):
                line = line.rstrip("\r\n")
                if not line.strip() or line.lstrip().startswith("#"):
                    continue
                c = [x.strip() for x in line.split("\t")]
                if len(c) < 4:
                    continue
                parts = c[4] if len(c) >= 5 and c[4] else ""
                pset = frozenset("" if q == "-" else q for q in parts.split("/")) if parts else frozenset(DEFAULT)
                d = c[5].upper() if len(c) >= 6 and c[5] else "AB"
                rows.append((c[0], c[1], c[2], c[3], pset, d, f"{name}:{no}"))
    return rows


def conj(kind, r, s, allow_short):
    if r[-1] != s[-1]:
        raise SystemExit(f"verb item must share its last kana: {r}/{s}")
    sr, ss = r[:-1], s[:-1]
    out = []

    def add(tail, exts):
        fr = sr + tail
        if len(fr) >= 3 or allow_short:
            pair = (fr, ss + tail)
            if pair not in out:
                out.append(pair)
        else:
            for e in exts:
                pair = (fr + e, ss + tail + e)
                if pair not in out:
                    out.append(pair)

    if kind == "v1":
        if r[-1] != "る":
            raise SystemExit(f"not ichidan: {r}")
        add("る", [])
        add("た", ["い", "ら"])
        add("て", ["い", "お", "く", "み", "か", "も", "は"])
        add("ま", ["す", "し", "せ"])
        add("な", ["い", "か", "け", "く"])
        add("よ", ["う"])
        add("れ", ["ば"])
        add("ら", ["れ"])
        add("ず", ["に"])
    else:
        if r[-1] not in GODAN:
            raise SystemExit(f"not godan: {r}")
        a, i, onb, e, o = GODAN[r[-1]]
        if r.endswith("いく") and s.endswith("行く"):
            onb = "っ"
        voiced = r[-1] in "ぐぬぶむ"
        add(r[-1], [])
        add(a, ["な", "れ"])
        if i == onb:
            add(i, ["ま", "て", "た"])
        else:
            add(i, ["ま", "に"])
            add(onb, ["で", "だ"] if voiced else ["て", "た"])
        add(e, ["ば", "る"])
        add(o, ["う"])
    return out


def parts_of(spec):
    if spec is None or spec == "":
        return None
    return ["" if p == "-" else p for p in spec.split(",")]


def expand_item(item, where):
    f = item.split("/")
    if f[0].startswith("@"):
        name = f[0][1:]
        if name not in MACROS:
            raise SystemExit(f"{where}: unknown macro {name}")
        p = f[1] if len(f) > 1 else ""
        d = f[2] if len(f) > 2 else ""
        return [(m, m, parts_of(p), d or None) for m in MACROS[name].split()]
    m = re.match(r"^(v1|v5)(!?):(.*)$", f[0])
    if m:
        if len(f) < 2:
            raise SystemExit(f"{where}: verb item needs reading/spelling: {item}")
        p = f[2] if len(f) > 2 else ""
        d = f[3] if len(f) > 3 else ""
        return [(r, s, parts_of(p), d or None) for (r, s) in conj(m.group(1), m.group(3), f[1], bool(m.group(2)))]
    reading = f[0]
    spelling = f[1] if len(f) > 1 and f[1] else reading
    p = f[2] if len(f) > 2 else ""
    d = f[3] if len(f) > 3 else ""
    return [(reading, spelling, parts_of(p), d or None)]


EXC, EXC_USED = set(), set()


def load_exclude():
    """exclude.txt: '<A|B> <reading> <spelling> : itemkey itemkey ...' (itemkey = the item's first field, or *)."""
    p = os.path.join(HERE, "exclude.txt")
    if not os.path.exists(p):
        return
    with open(p, encoding="utf-8") as fh:
        for raw in fh:
            line = raw.strip()
            if not line or line.startswith("#"):
                continue
            head, body = line.split(" : ", 1)
            kind, hr, hs = head.split()
            for key in body.split():
                EXC.add((kind, hr, hs, key))


def read_dsl():
    load_exclude()
    entries = []
    for path in sorted(glob.glob(os.path.join(HERE, "dsl", "*.txt"))):
        src = os.path.basename(path)
        with open(path, encoding="utf-8") as fh:
            for no, raw in enumerate(fh, 1):
                line = raw.rstrip("\r\n")
                where = f"{src}:{no}"
                if not line.strip() or line.startswith("#"):
                    continue
                if line.startswith("= "):
                    entries.append(("#", "# ===== " + line[2:].strip() + " ====="))
                    continue
                if " : " not in line:
                    raise SystemExit(f"{where}: missing ' : ' -> {line}")
                head, body = line.split(" : ", 1)
                h = head.split()
                if h[0] not in ("A", "B") or len(h) < 3:
                    raise SystemExit(f"{where}: bad header -> {head}")
                kind, hr, hs = h[0], h[1], h[2]
                hp, hd = None, None
                for extra in h[3:]:
                    if extra.startswith("p="):
                        hp = parts_of(extra[2:])
                    elif extra.startswith("d="):
                        hd = extra[2:]
                    else:
                        raise SystemExit(f"{where}: bad header option {extra}")
                for item in body.split():
                    if src != "06.txt":
                        hit = [k for k in ((kind, hr, hs, item.split("/")[0]), (kind, hr, hs, "*")) if k in EXC]
                        if hit:
                            EXC_USED.update(hit)
                            continue
                    for (r, s, p, d) in expand_item(item, where):
                        plist = p if p is not None else hp
                        direction = (d or hd or (kind if r == s else "AB")).upper()
                        if kind == "A":
                            row = [hr, hs, r, s]
                        else:
                            row = [r, s, hr, hs]
                        ar, a_s, br, bs = row
                        if not is_hira(ar) or not is_hira(br) or len(br) < 2 or not a_s or not bs \
                                or any(ch in a_s + bs for ch in " 　、。,/@:") or direction not in ("A", "B", "AB"):
                            raise SystemExit(f"{where}: bad line {row} from item {item}")
                        if plist is not None:
                            for q in plist:
                                if q and (not is_hira(q) or len(q) > 3):
                                    raise SystemExit(f"{where}: bad particle {q} in {item}")
                        pset = frozenset(plist) if plist is not None else frozenset(DEFAULT)
                        entries.append(["L", ar, a_s, br, bs, plist, direction, where, pset])
    return entries


def scan():
    ex = load_existing()
    for rd in READINGS:
        a, b = {}, {}
        for (ar, a_s, br, bs, _p, _d, _w) in ex:
            if ar == rd:
                a[a_s] = a.get(a_s, 0) + 1
            if br == rd:
                b[bs] = b.get(bs, 0) + 1
        if a or b:
            print(rd, "A", a, "B", b)
    print("existing rows", len(ex))


def load_mozc():
    by_reading = {}
    for p in sorted(glob.glob(os.path.join(MOZC, "dictionary0*.txt"))):
        with open(p, encoding="utf-8") as f:
            for line in f:
                c = line.rstrip("\n").split("\t")
                if len(c) >= 5:
                    by_reading.setdefault(c[0], set()).add(c[4])
    return by_reading, sorted(by_reading)


def main():
    if len(sys.argv) > 1 and sys.argv[1] == "scan":
        scan()
        return
    entries = read_dsl()
    ex = load_existing()
    log = []
    lines = [e for e in entries if e[0] == "L"]
    dead = set()  # ids of dropped lines

    # 1. exact duplicates inside the DSL (same ar, br, spellings): keep the first
    seen = {}
    pair_sp = {}
    for e in lines:
        k4 = (e[1], e[2], e[3], e[4])
        if k4 in seen:
            first = seen[k4]  # the same line twice: one line with the union of the particles
            if first[5] is None or e[5] is None:
                first[5] = None
                first[8] = frozenset(DEFAULT)
            else:
                first[5] = first[5] + [q for q in e[5] if q not in first[5]]
                first[8] = frozenset(first[5])
            if first[6] != e[6]:
                first[6] = "AB"
            dead.add(id(e))
            continue
        seen[k4] = e
        pair_sp.setdefault((e[1], e[3]), []).append(e)
    # 2. the same (Ar, Br) with two spellings inside the DSL: drop all of them
    for (ar, br), lst in pair_sp.items():
        if len({(e[2], e[4]) for e in lst}) > 1:
            for e in lst:
                dead.add(id(e))
            log.append("SELF-CONFLICT " + ar + "+" + br + ": " + " | ".join(f"{e[2]}/{e[4]} ({e[7]})" for e in lst))
    # 3. against the existing table
    ex_pair = {}
    for r in ex:
        ex_pair.setdefault((r[0], r[2]), []).append(r)
    ndup = 0
    for e in lines:
        if id(e) in dead:
            continue
        for r in ex_pair.get((e[1], e[3]), []):
            if (r[1], r[3]) == (e[2], e[4]):
                ndup += 1
                dead.add(id(e))
                break
            dead.add(id(e))
            log.append(f"EXT-CONFLICT {e[1]}+{e[3]}: mine {e[2]}/{e[4]} ({e[7]}) vs {r[1]}/{r[3]} ({r[6]})")
            break
    # 4. prefix overlaps (same Ar, one Br extends the other, overlapping particles, different spellings)
    by_ar = {}
    for r in ex:
        by_ar.setdefault(r[0], []).append(("X", r[0], r[1], r[2], r[3], None, r[5], r[6], r[4]))
    for e in lines:
        if id(e) not in dead:
            by_ar.setdefault(e[1], []).append(e)
    for ar, lst in by_ar.items():
        mine = [e for e in lst if e[0] == "L"]
        if not mine:
            continue
        for x in lst:
            for y in lst:
                if x is y or (x[0] == "X" and y[0] == "X") or id(x) in dead or id(y) in dead:
                    continue
                if y[3].startswith(x[3]) and y[3] != x[3] and (x[8] & y[8]):
                    if x[2] != y[2] or not y[4].startswith(x[4]):
                        victim = x if x[0] == "L" else y  # the shorter prefix goes, unless it is an existing line
                        dead.add(id(victim))
                        log.append(f"PREFIX {ar}: {x[2]}+{x[3]}/{x[4]} ({x[7]}) vs {y[2]}+{y[3]}/{y[4]} ({y[7]}) -> dropped {victim[3]}")
    # 5. As of one line is the tail of another line's As, same Br, different Bs (商品 inside 新商品)
    by_br = {}
    for r in ex:
        if "B" in r[5]:
            by_br.setdefault(r[2], []).append(("X", r[0], r[1], r[2], r[3], None, r[5], r[6], r[4]))
    for e in lines:
        if id(e) not in dead and "B" in e[6]:
            by_br.setdefault(e[3], []).append(e)
    for br, lst in by_br.items():
        mine = [e for e in lst if e[0] == "L"]
        if not mine:
            continue
        for x in mine:
            for y in lst:
                if x is y or id(x) in dead or id(y) in dead or x[4] == y[4] or x[2] == y[2]:
                    continue
                if not (x[8] & y[8]):
                    continue
                if y[2].endswith(x[2]) or x[2].endswith(y[2]):
                    if y[0] == "X":
                        victim = x
                    else:
                        victim = x if len(x[2]) <= len(y[2]) else y
                    dead.add(id(victim))
                    log.append(f"AS-TAIL {br}: {x[2]}->{x[4]} ({x[7]}) vs {y[2]}->{y[4]} ({y[7]}) -> dropped {victim[2]}")

    # ---- dictionary warnings for my own lines (nouns only; conjugated prefixes are expected to warn) ----
    by_reading, readings = load_mozc()
    warns = []
    for e in lines:
        if id(e) in dead:
            continue
        _, ar, a_s, br, bs = e[:5]
        if a_s != ar and a_s not in by_reading.get(ar, ()):
            warns.append(f"AS {e[7]}: {ar} {a_s}")
        if bs != br and not has_hira(bs):
            ok = False
            i = bisect.bisect_left(readings, br)
            while i < len(readings) and readings[i].startswith(br) and not ok:
                ok = any(s.startswith(bs) for s in by_reading[readings[i]])
                i += 1
            if not ok:
                warns.append(f"BS {e[7]}: {br} {bs}")

    # ---- write ----
    groups, by_title, g = [], {}, None
    for e in entries:
        if e[0] == "#":
            if e[1] not in by_title:  # a header seen before (06.txt): its lines join the first group of that name
                by_title[e[1]] = [e]
                groups.append(by_title[e[1]])
            g = by_title[e[1]]
        elif id(e) not in dead:
            g.append(e)
    print("unused exclusions:", sorted(EXC - EXC_USED))
    def pack(limit):
        files, cur, count = [], [], 0
        for g in groups:
            n = sum(1 for e in g if e[0] == "L")
            if count and count + n > limit:
                files.append(cur)
                cur, count = [], 0
            for e in g:
                if e[0] == "#":
                    cur.append(e[1])
                else:
                    _, ar, a_s, br, bs, plist, direction = e[:7]
                    cols = [ar, a_s, br, bs]
                    ptxt = "/".join(p if p else "-" for p in plist) if plist is not None else ""
                    if ptxt or direction != "AB":
                        cols.append(ptxt)
                    if direction != "AB":
                        cols.append(direction)
                    cur.append("\t".join(cols))
            count += n
        if cur:
            files.append(cur)
        return files

    alive = sum(1 for e in lines if id(e) not in dead)
    limit = 500
    files = pack(limit)
    while len(files) > LAST - FIRST + 1 and limit < 620:
        limit += 10
        files = pack(limit)
    print(f"{alive} live lines, per-file limit {limit}")
    if len(files) > LAST - FIRST + 1:
        raise SystemExit(f"too many files: {len(files)}")
    total = 0
    for k in range(LAST - FIRST + 1):
        p = os.path.join(SRC, my_name(FIRST + k))
        if k < len(files):
            with open(p, "w", encoding="utf-8", newline="\n") as fh:
                fh.write(HEADER)
                fh.write("\n".join(files[k]) + "\n")
            n = sum(1 for l in files[k] if not l.startswith("#"))
            total += n
            print(f"{os.path.basename(p)}: {n} lines")
        elif os.path.exists(p):
            os.remove(p)  # a stale file of an earlier run of this generator (the name range is mine only)
    print(f"total {total} lines in {len(files)} files; {ndup} duplicates of existing lines skipped")
    with open(os.path.join(HERE, "dropped.txt"), "w", encoding="utf-8") as fh:
        fh.write("\n".join(log) + "\n")
    with open(os.path.join(HERE, "warnings.txt"), "w", encoding="utf-8") as fh:
        fh.write("\n".join(warns) + "\n")
    kinds = {}
    for l in log:
        kinds[l.split()[0]] = kinds.get(l.split()[0], 0) + 1
    print("dropped:", kinds, "-> dropped.txt;", len(warns), "dictionary warnings -> warnings.txt")
    # per group counts
    for g in groups:
        if g and g[0][0] == "#":
            print("  ", g[0][1].strip("# ="), sum(1 for e in g if e[0] == "L"))


if __name__ == "__main__":
    main()
