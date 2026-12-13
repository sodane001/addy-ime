# -*- coding: utf-8 -*-
"""Expand the compact DSL sources (p*.dsl in this folder) into colloc_v121_daily_N.tsv files.

DSL line:   Ar As: item; item; ...
item:       Br[=Bs][:suf,suf|%macro][@particles][!dir]
            no '=' -> Bs = Br and dir = A (the partner only decides the first word)
"""
import glob
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT_DIR = sys.argv[1]
MAX_LINES = 560
DEFAULT = ["を", "が", "に", "で", "は", "も", "の", "と", "へ", "から", "まで", "より", "や", ""]
MACROS = {
    "%ku": "い,く,き,か,け",
    "%ru": "っ,る,り,ら,れ",
    "%mu": "ん,む,み,ま,め",
    "%su": "し,す,さ,せ",
    "%tu": "っ,つ,ち,た,て",
    "%u": "っ,う,い,わ,え",
    "%gu": "い,ぐ,ぎ,が,げ",
    "%bu": "ん,ぶ,び,ば,べ",
    "%1": "る,て,た,ま,な",
    "%i": "い,く,か,さ,す",
}


def is_hira(s):
    return bool(s) and all(("ぁ" <= c <= "ゖ") or c == "ー" for c in s)


U_VERBS = set("買会合遭吸言追舞飼酔這負問食使縫沿")
GU_VERBS = set("研注継泳脱嗅漕")
ADJ = set("濃良無")
SKIP = {"いい", "ない", "よい", "こい", "せい"}


def safe_forms(r, s):
    """A two-kana prefix ending in っ/ん/い also starts many adverbs (もっと, のんびり, さいきん): lengthen it."""
    if len(r) != 2 or r[-1] != s[-1] or r[-1] not in "っんい" or r in SKIP:
        return [(r, s)]
    last = r[-1]
    if last == "っ":
        return [(r + "て", s + "て"), (r + "た", s + "た")]
    if last == "ん":
        return [(r + "で", s + "で"), (r + "だ", s + "だ")]
    stem = s[:-1]
    if s == r:
        return [(r + "て", s + "て"), (r + "た", s + "た")]
    if stem in ADJ:
        return [(r, s)]
    if stem in U_VERBS:
        return [(r + "ます", s + "ます"), (r + "たい", s + "たい"), (r + "に", s + "に")]
    if stem in GU_VERBS:
        return [(r + "で", s + "で"), (r + "だ", s + "だ")]
    return [(r + "て", s + "て"), (r + "た", s + "た")]


def main():
    out_lines = []  # ("#", text) or ("r", row)
    problems = []
    seen = {}
    rows = []
    for path in sorted(glob.glob(os.path.join(HERE, "p*.dsl"))):
        with open(path, encoding="utf-8") as f:
            for no, line in enumerate(f, 1):
                line = line.rstrip("\r\n")
                where = f"{os.path.basename(path)}:{no}"
                if not line.strip():
                    continue
                if line.startswith("#"):
                    out_lines.append(("#", line))
                    continue
                if ":" not in line:
                    problems.append(f"{where}: no head: {line}")
                    continue
                head, body = line.split(":", 1)
                hp = head.split()
                if len(hp) != 2:
                    problems.append(f"{where}: bad head: {head}")
                    continue
                ar, a_s = hp
                if not is_hira(ar):
                    problems.append(f"{where}: Ar not hira: {ar}")
                    continue
                for item in body.split(";"):
                    item = item.strip()
                    if not item:
                        continue
                    d = None
                    if "!" in item:
                        item, d = item.split("!", 1)
                        d = d.strip().upper()
                    parts = ""
                    if "@" in item:
                        item, parts = item.split("@", 1)
                        parts = parts.strip()
                    sufs = [""]
                    if ":" in item:
                        item, s = item.split(":", 1)
                        s = MACROS.get(s.strip(), s.strip())
                        sufs = [x.strip() for x in s.split(",")]
                    if "=" in item:
                        br, bs = [x.strip() for x in item.split("=", 1)]
                        if d is None:
                            d = "AB"
                    else:
                        br = bs = item.strip()
                        if d is None:
                            d = "A"
                    pairs = []
                    for suf in sufs:
                        pairs.extend(safe_forms(br + suf, bs + suf))
                    for r, s in pairs:
                        if not is_hira(r) or len(r) < 2:
                            problems.append(f"{where}: bad Br '{r}' in {line[:30]}")
                            continue
                        if not s or any(ch in a_s + s for ch in " 　、。"):
                            problems.append(f"{where}: bad spelling '{s}'")
                            continue
                        # okurigana sanity: hiragana at either end of Bs must also be at that end of Br
                        k = len(s)
                        while k > 0 and "ぁ" <= s[k - 1] <= "ゖ":
                            k -= 1
                        tail = s[k:]
                        k = 0
                        while k < len(s) and "ぁ" <= s[k] <= "ゖ":
                            k += 1
                        lead = s[:k]
                        if s != r and ((tail and not r.endswith(tail)) or (lead and not r.startswith(lead))):
                            problems.append(f"{where}: OKURI {ar}/{a_s} {r}->{s}")
                        plist = tuple(parts.split("/")) if parts else ()
                        for p in plist:
                            if p != "-" and not (is_hira(p) and len(p) <= 3):
                                problems.append(f"{where}: bad particle '{p}'")
                        key = (ar, r, plist)
                        if key in seen:
                            if seen[key][0] != (a_s, s):
                                problems.append(f"{where}: CONFLICT {ar}+{r} {a_s}/{s} vs {seen[key]}")
                            continue
                        seen[key] = ((a_s, s), where)
                        row = (ar, a_s, r, s, parts, d, where)
                        rows.append(row)
                        out_lines.append(("r", row))
    # overlap analysis: same Ar, Br equal or prefix-related, intersecting particles, different spelling
    by_ar = {}
    for row in rows:
        by_ar.setdefault(row[0], []).append(row)

    def pset(parts):
        if not parts:
            return set(DEFAULT)
        return set("" if p == "-" else p for p in parts.split("/"))

    for ar, rs in by_ar.items():
        for i in range(len(rs)):
            for j in range(i + 1, len(rs)):
                a, b = rs[i], rs[j]
                if not (a[2].startswith(b[2]) or b[2].startswith(a[2])):
                    continue
                if not (pset(a[4]) & pset(b[4])):
                    continue
                if a[1] != b[1]:
                    problems.append(f"OVERLAP-A {ar}: {a[1]}+{a[2]}({a[4]}) [{a[6]}] vs {b[1]}+{b[2]}({b[4]}) [{b[6]}]")
                elif a[5] != "A" and b[5] != "A":
                    short, long_ = (a, b) if len(a[2]) <= len(b[2]) else (b, a)
                    if a[2] == b[2]:
                        if a[3] != b[3]:
                            problems.append(f"OVERLAP-B {ar}/{a[1]}: {a[2]}->{a[3]}({a[4]}) vs {b[3]}({b[4]})")
                    elif not long_[3].startswith(short[3]):
                        problems.append(f"OVERLAP-B {ar}/{a[1]}: {short[2]}->{short[3]} vs {long_[2]}->{long_[3]}")
    # write
    for old in glob.glob(os.path.join(OUT_DIR, "colloc_v121_daily_*.tsv")):
        os.remove(old)
    files, cur, cnt = [], [], 0
    for kind, v in out_lines:
        if kind == "#" and cnt >= MAX_LINES - 80:
            files.append(cur)
            cur, cnt = [], 0
        if kind == "#":
            cur.append(v)
        else:
            ar, a_s, r, s, parts, d, _ = v
            f = [ar, a_s, r, s]
            if parts or d != "AB":
                f.append(parts)
            if d != "AB":
                f.append(d)
            cur.append("\t".join(f))
            cnt += 1
    if cur:
        files.append(cur)
    names = []
    for n, lines in enumerate(files, 1):
        name = os.path.join(OUT_DIR, f"colloc_v121_daily_{n}.tsv")
        with open(name, "w", encoding="utf-8", newline="\n") as f:
            f.write("# Addy IME v1.2.1 collocations: everyday short nouns with homophones (daily life) - part %d\n" % n)
            f.write("# Ar\tAs\tBr\tBs\t[particles]\t[dir]\n")
            f.write("\n".join(lines) + "\n")
        names.append((name, sum(1 for x in lines if not x.startswith("#"))))
    with open(os.path.join(HERE, "gen_report.txt"), "w", encoding="utf-8") as f:
        for p in problems:
            f.write(p + "\n")
        f.write(f"rows={len(rows)} problems={len(problems)}\n")
        for name, n in names:
            f.write(f"{name}\t{n}\n")


main()
