"""Expand specB_*.txt (this folder) into colloc_v121_verbs_40.tsv … _51.tsv. Writes ONLY those file names.

Spec syntax (same idea as colloc_gen/verbs/gen.py):
    # comment
    >> Br:Bs [Br:Bs ...] TYPE [p=を/が/-] [d=A|B|AB] [e=SET | o=x,y]
    よみ=表記 ...
TYPE  f = pairs as they are;  s = each pair is a stem, expanded with the endings of e=SET (or o=list)
Lines that conflict with (or duplicate) a line of any other table file are dropped and logged.
"""
import glob
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = r"D:\自作ソフト\Addy IME\開発中バージョン\v1.2.1\dict\src"
FIRST, LAST, MAX_LINES = 40, 51, 600
MINE = re.compile(r"colloc_v121_verbs_(4\d|5[01])\.tsv$")
DEFAULT_PARTICLES = ["を", "が", "に", "で", "は", "も", "の", "と", "へ", "から", "まで", "より", "や", ""]

SETS = {
    "K": ["いた", "いて", "く", "きま", "きた", "きな", "きに", "かな", "かれ", "かせ", "け", "こう"],
    "K6": ["いた", "いて", "く", "きま", "かな", "け"],
    "R": ["った", "って", "る", "りま", "りた", "りな", "りに", "らな", "られ", "らせ", "れば", "ろう"],
    "R6": ["った", "って", "る", "りま", "らな", "られ"],
    "S": ["した", "して", "す", "しま", "さな", "され", "させ", "せ", "そう"],
    "T": ["った", "って", "つ", "ちま", "ちた", "ちな", "たな", "たれ", "たせ", "て"],
    "M": ["んだ", "んで", "む", "みま", "みた", "みな", "まな", "まれ", "ませ", "め", "もう"],
    "B": ["んだ", "んで", "ぶ", "びま", "びた", "びな", "ばな", "ばれ", "ばせ", "べ", "ぼう"],
    "I": ["る", "た", "て", "ま", "な", "られ", "よう", "れば"],
    "I5": ["る", "た", "て", "ま", "な"],
    "E": ["る", "た", "て", "ま", "な", "そ", "れば"],
    "A": ["い", "く", "かっ", "けれ", "さ", "す", "そ"],
    "A5": ["い", "く", "かっ", "けれ", "す"],
}


def is_hira(s):
    return bool(s) and all(("ぁ" <= c <= "ゖ") or c == "ー" for c in s)


def pset_of(parts):
    return frozenset(DEFAULT_PARTICLES if not parts else ["" if p == "-" else p for p in parts.split("/")])


def load_existing():
    by_noun = {}  # ar -> list of (br, pset, as, bs, where)
    for p in sorted(glob.glob(os.path.join(SRC, "colloc_v121_*.tsv"))):
        if MINE.search(p):
            continue
        with open(p, encoding="utf-8") as f:
            for no, line in enumerate(f, 1):
                line = line.rstrip("\r\n")
                if not line.strip() or line.lstrip().startswith("#"):
                    continue
                c = [x.strip() for x in line.split("\t")]
                if len(c) < 4:
                    continue
                parts = c[4] if len(c) >= 5 else ""
                by_noun.setdefault(c[0], []).append((c[2], pset_of(parts), c[1], c[3], f"{os.path.basename(p)}:{no}"))
    return by_noun


def parse_header(line, where):
    pairs, typ, parts, direction, ends = [], None, "", "", None
    for t in line[2:].split():
        if t.startswith("p="):
            parts = t[2:]
        elif t.startswith("d="):
            direction = t[2:]
        elif t.startswith("e="):
            ends = SETS[t[2:]]
        elif t.startswith("o="):
            ends = t[2:].split(",")
        elif ":" in t:
            a, b = t.split(":")
            pairs.append((a, b))
        elif t in ("f", "s"):
            typ = t
        else:
            raise SystemExit(f"{where}: bad header token {t}")
    if typ is None or not pairs or (typ == "s" and not ends):
        raise SystemExit(f"{where}: bad header: {line}")
    out = pairs if typ == "f" else [(br + e, bs + e) for br, bs in pairs for e in ends]
    for br, bs in out:
        if not is_hira(br) or len(br) < 2:
            raise SystemExit(f"{where}: bad Br {br}")
    return out, parts, direction


def clash(br1, a1, b1, br2, a2, b2):
    """True when two lines of one noun (overlapping particles) disagree; br1/br2 equal or nested."""
    if br1 == br2:
        return (a1, b1) != (a2, b2)
    if br2.startswith(br1):
        return a1 != a2 or not b2.startswith(b1)
    if br1.startswith(br2):
        return a1 != a2 or not b1.startswith(b2)
    return False


def main():
    existing = load_existing()
    mine = {}           # ar -> list of (br, pset, as, bs, where)
    lines_out, log, problems = [], [], []
    n_data, section, per_section = 0, "", {}
    for path in sorted(glob.glob(os.path.join(HERE, "specB_*.txt"))):
        headers, fresh = [], False
        with open(path, encoding="utf-8") as f:
            for no, raw in enumerate(f, 1):
                line = raw.strip()
                where = f"{os.path.basename(path)}:{no}"
                if not line:
                    continue
                if line.startswith("#"):
                    lines_out.append((line, False))
                    section = line
                    continue
                if line.startswith(">>"):
                    if not fresh:
                        headers = []
                    headers.append(parse_header(line, where) + (line[2:].strip(),))
                    fresh = True
                    continue
                if fresh:
                    lines_out.append(("# " + " | ".join(h[3] for h in headers), False))
                fresh = False
                for tok in line.split():
                    if "=" not in tok:
                        raise SystemExit(f"{where}: bad noun token {tok}")
                    ar, a_s = tok.split("=", 1)
                    if not is_hira(ar) or not a_s:
                        raise SystemExit(f"{where}: bad noun token {tok}")
                    for pairs, parts, direction, _h in headers:
                        ps = pset_of(parts)
                        for br, bs in pairs:
                            skip = False
                            for br2, ps2, a2, b2, w2 in existing.get(ar, ()):
                                if not (ps & ps2):
                                    continue
                                if br2 == br and (a2, b2) == (a_s, bs) and ps <= ps2:
                                    log.append(f"DUP  {where}: {ar}+{br} already at {w2}")
                                    skip = True
                                    break
                                if clash(br, a_s, bs, br2, a2, b2):
                                    log.append(f"DROP {where}: {ar}+{br} [{parts}] {a_s}/{bs} vs {br2} {a2}/{b2} at {w2}")
                                    skip = True
                                    break
                            if skip:
                                continue
                            dup = False
                            for br2, ps2, a2, b2, w2 in mine.get(ar, ()):
                                if not (ps & ps2):
                                    continue
                                if br2 == br and (a2, b2) == (a_s, bs):
                                    if ps <= ps2:
                                        dup = True
                                        break
                                    continue
                                if clash(br, a_s, bs, br2, a2, b2):
                                    problems.append(f"OWN  {where}: {ar}+{br} [{parts}] {a_s}/{bs} vs {br2} {a2}/{b2} at {w2}")
                                    dup = True
                                    break
                            if dup:
                                continue
                            mine.setdefault(ar, []).append((br, ps, a_s, bs, where))
                            cols = [ar, a_s, br, bs]
                            if parts or direction:
                                cols.append(parts)
                            if direction:
                                cols.append(direction)
                            lines_out.append(("\t".join(cols), True))
                            n_data += 1
                            per_section[section] = per_section.get(section, 0) + 1
    files, cur, cnt = [], [], 0
    for text, is_data in lines_out:
        if is_data and cnt >= MAX_LINES:
            tail = []
            while cur and cur[-1].startswith("#"):
                tail.insert(0, cur.pop())
            files.append(cur)
            cur, cnt = tail, 0
        cur.append(text)
        cnt += 1 if is_data else 0
    if cur:
        files.append(cur)
    with open(os.path.join(HERE, "gen_report.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(problems + log) + "\n")
    for s, n in per_section.items():
        print(f"{n:5d} {s}")
    print(f"{n_data} data lines, {len(files)} files, {len(problems)} own problems, {len(log)} dropped/dup")
    for p in problems[:40]:
        print(p)
    if len(files) > LAST - FIRST + 1:
        raise SystemExit("too many lines for verbs_40..51: nothing written")
    if "--dry" in sys.argv:
        return
    import time

    def retry(fn):
        for attempt in range(40):
            try:
                return fn()
            except PermissionError:
                time.sleep(0.5)
        return fn()

    def write_one(path, text):
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)

    for i, chunk in enumerate(files, FIRST):
        text = "# Addy IME v1.2.1 collocations: 異字同訓 verbs/adjectives + typical nouns (part %d)\n" % i
        text += "\n".join(chunk) + "\n"
        retry(lambda: write_one(os.path.join(SRC, f"colloc_v121_verbs_{i}.tsv"), text))
        print("wrote", f"colloc_v121_verbs_{i}.tsv", sum(1 for t in chunk if not t.startswith("#")))
    for i in range(FIRST + len(files), LAST + 1):   # stale files of an earlier, longer run (only my own names)
        old = os.path.join(SRC, f"colloc_v121_verbs_{i}.tsv")
        if os.path.exists(old):
            retry(lambda: os.remove(old))


if __name__ == "__main__":
    main()
