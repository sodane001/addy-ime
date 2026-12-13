"""verbsA generator: expands spec_*.txt (this folder) into colloc_v121_verbs_28..39.tsv ONLY.

    >> stem:kanji [stem:kanji ...] TYPE [p=を/が/-] [d=A|B|AB] [x=..] [o=..] [a=..]
    よみ=表記 ...
TYPE f = as is; k g s t n b m r w = short godan endings; K G T M B R = long (safe) godan endings.
a= extra endings appended, x= endings removed, o= only these endings.
Lines that duplicate / conflict with / are nested-inconsistent with the existing table are dropped (reported).
"""
import glob
import os
import re
import sys

SRC = r"D:\自作ソフト\Addy IME\開発中バージョン\v1.2.1\dict\src"
HERE = os.path.dirname(os.path.abspath(__file__))
FIRST, LAST, MAXL = 28, 39, 650
# header trims applied after the specs were written (line budget)
TRIM = [
    (">> す:住 M p=に o=んだ,んで,む,みま,みた,まな,める", ">> す:住 M p=に o=んだ,んで,む,みま,みた"),
    ("すみま:済みま すまな:済まな f", "すみま:済みま f"),
    ("o=った,って,つ,ちま,たな,たれ", "o=った,って,つ,ちま,たな"),
    (">> つか:使 w p=を x=お", ">> つか:使 w p=を x=お,え"),
    (">> つく:作 r p=を x=ろ a=ろう", ">> つく:作 r p=を x=ろ,れ"),
    (">> と:飛 B p=が/は/も o=んだ,んで,ぶ,びま,ばな,べば", ">> と:飛 B p=が/は/も o=んだ,んで,ぶ,びま,ばな"),
    (">> と:解 K p=を o=いた,いて,く,きま,かな,かれ,こう", ">> と:解 K p=を o=いた,いて,く,きま,かな"),
    (">> つ:継 G p=を o=いだ,いで,ぐ,ぎま,ぎた,がな,がせ,ごう", ">> つ:継 G p=を o=いだ,いで,ぐ,ぎま,がな,がせ"),
    (">> つ:注 G p=を o=いだ,いで,ぐ,ぎま,ぎた,がな,がれ", ">> つ:注 G p=を o=いだ,いで,ぐ,ぎま,がな"),
    ("o=いた,いて,く,きま,かな,こう", "o=いた,いて,く,きま,かな"),
]
ALIAS = {"うぃすきー=ウイスキー": "ういすきー=ウイスキー"}
MOZC = os.path.normpath(os.path.join(SRC, "..", "..", "..", "v0.8.0", "dict", "mozc"))


def load_mozc():
    by_reading = {}
    for p in sorted(glob.glob(os.path.join(MOZC, "dictionary0*.txt"))):
        with open(p, encoding="utf-8") as f:
            for line in f:
                c = line.rstrip("\n").split("\t")
                if len(c) >= 5:
                    by_reading.setdefault(c[0], set()).add(c[4])
    return by_reading
DEFP = ["を", "が", "に", "で", "は", "も", "の", "と", "へ", "から", "まで", "より", "や", ""]
END = {
    "k": ["い", "く", "き", "か", "け", "こ"],
    "g": ["い", "ぐ", "ぎ", "が", "げ", "ご"],
    "s": ["し", "す", "さ", "せ", "そ"],
    "t": ["っ", "つ", "ち", "た", "て", "と"],
    "b": ["ん", "ぶ", "び", "ば", "べ", "ぼ"],
    "m": ["ん", "む", "み", "ま", "め", "も"],
    "r": ["っ", "る", "り", "ら", "れ", "ろ"],
    "w": ["っ", "う", "い", "わ", "え", "お"],
    "K": ["いた", "いて", "く", "きま", "きた", "きに", "かな", "かれ", "けば", "こう"],
    "G": ["いだ", "いで", "ぐ", "ぎま", "ぎた", "がな", "がれ", "げば", "ごう"],
    "T": ["った", "って", "つ", "ちま", "ちた", "ちに", "たな", "たれ", "てば", "とう"],
    "M": ["んだ", "んで", "む", "みま", "みた", "みに", "まな", "まれ", "めば", "もう"],
    "B": ["んだ", "んで", "ぶ", "びま", "びた", "びに", "ばな", "べば", "ぼう"],
    "R": ["った", "って", "る", "りま", "りた", "りに", "らな", "られ", "ろう"],
}


def is_hira(s):
    return bool(s) and all(("ぁ" <= c <= "ゖ") or c == "ー" for c in s)


def mine_name(p):
    m = re.match(r"colloc_v121_verbs_(\d+)\.tsv$", os.path.basename(p))
    return bool(m) and FIRST <= int(m.group(1)) <= LAST


def later_name(p):
    # files of other agents that sort after ours: they drop, not us
    m = re.match(r"colloc_v121_verbs_(\d+)\.tsv$", os.path.basename(p))
    return bool(m) and int(m.group(1)) > LAST


def load_existing():
    table = {}
    for p in sorted(glob.glob(os.path.join(SRC, "colloc_v121_*.tsv"))):
        if mine_name(p) or later_name(p):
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
                ps = frozenset(DEFP if not parts else ["" if x == "-" else x for x in parts.split("/")])
                table.setdefault(c[0], []).append((c[2], ps, c[1], c[3], f"{os.path.basename(p)}:{no}"))
    return table


def clash(table, ar, a_s, br, bs, ps):
    """None = fine, else (kind, where)."""
    for br2, ps2, a2, b2, w2 in table.get(ar, ()):
        if not (ps & ps2):
            continue
        if br2 == br:
            if (a2, b2) != (a_s, bs):
                return ("CONFLICT", w2, a2, b2)
            if ps2 >= ps:
                return ("DUP", w2, a2, b2)
        elif br.startswith(br2):
            if a2 != a_s or not bs.startswith(b2):
                return ("NEST", w2, a2, b2)
            if ps2 >= ps:
                return ("COVERED", w2, a2, b2)
        elif br2.startswith(br):
            if a2 != a_s or not b2.startswith(bs):
                return ("NEST", w2, a2, b2)
    return None


def parse_header(line, where):
    pairs, typ, parts, direction, excl, only, add = [], None, "", "", set(), None, []
    for t in line[2:].split():
        if t.startswith("p="):
            parts = t[2:]
        elif t.startswith("d="):
            direction = t[2:]
        elif t.startswith("x="):
            excl = set(t[2:].split(","))
        elif t.startswith("o="):
            only = t[2:].split(",")
        elif t.startswith("a="):
            add = t[2:].split(",")
        elif ":" in t:
            a, b = t.split(":")
            pairs.append((a, b))
        elif t in END or t == "f":
            typ = t
        else:
            raise SystemExit(f"{where}: bad header token {t}")
    if typ is None or not pairs:
        raise SystemExit(f"{where}: header needs pairs and a type: {line}")
    out = []
    for br, bs in pairs:
        if typ == "f":
            out.append((br, bs))
        else:
            ends = only if only is not None else [e for e in END[typ] if e not in excl]
            for e in list(ends) + add:
                out.append((br + e, bs + e))
    for br, bs in out:
        if not is_hira(br) or len(br) < 2:
            raise SystemExit(f"{where}: bad Br {br}")
    return out, parts, direction


def main():
    existing = load_existing()
    mozc = load_mozc()
    nodict = set()
    mine = {}
    out, report, stats = [], [], []
    n = 0
    section, sec_n, sec_drop = None, 0, 0
    for path in sorted(glob.glob(os.path.join(HERE, "spec_*.txt"))):
        headers, fresh = [], False
        with open(path, encoding="utf-8") as f:
            for no, raw in enumerate(f, 1):
                line = raw.strip()
                where = f"{os.path.basename(path)}:{no}"
                if not line:
                    continue
                if line.startswith("#"):
                    if section is not None:
                        stats.append(f"{sec_n:5d} kept {sec_drop:5d} dropped  {section}")
                    section, sec_n, sec_drop = line, 0, 0
                    out.append((line, False))
                    continue
                if line.startswith(">>"):
                    for old_h, new_h in TRIM:
                        line = line.replace(old_h, new_h)
                    if not fresh:
                        headers = []
                    headers.append(parse_header(line, where) + (line[2:].strip(),))
                    fresh = True
                    continue
                if fresh:
                    out.append(("# " + " | ".join(h[3] for h in headers), False))
                fresh = False
                for tok in line.split():
                    if "=" not in tok:
                        raise SystemExit(f"{where}: bad noun token {tok}")
                    tok = ALIAS.get(tok, tok)
                    ar, a_s = tok.split("=", 1)
                    if not is_hira(ar):
                        raise SystemExit(f"{where}: noun reading not hiragana: {tok}")
                    if a_s != ar and a_s not in mozc.get(ar, ()):
                        if tok not in nodict:
                            nodict.add(tok)
                            report.append(f"NODICT\tspec\t{where}\t{tok}")
                        continue
                    for pairs, parts, direction, _h in headers:
                        ps = frozenset(DEFP if not parts else ["" if p == "-" else p for p in parts.split("/")])
                        for br, bs in pairs:
                            c = clash(existing, ar, a_s, br, bs, ps)
                            src = "existing"
                            if c is None:
                                c = clash(mine, ar, a_s, br, bs, ps)
                                src = "mine"
                            if c is not None:
                                sec_drop += 1
                                if not (src == "mine" and c[0] in ("DUP", "COVERED")):
                                    report.append(f"{c[0]}\t{src}\t{where}\t{ar} {a_s} {br} {bs} [{parts}]\tvs {c[2]}/{c[3]} at {c[1]}")
                                continue
                            mine.setdefault(ar, []).append((br, ps, a_s, bs, where))
                            cols = [ar, a_s, br, bs]
                            if parts or direction:
                                cols.append(parts)
                            if direction:
                                cols.append(direction)
                            out.append(("\t".join(cols), True))
                            n += 1
                            sec_n += 1
    if section is not None:
        stats.append(f"{sec_n:5d} kept {sec_drop:5d} dropped  {section}")
    files, cur, cnt = [], [], 0
    for text, is_data in out:
        if is_data and cnt >= MAXL:
            tail = []
            while cur and cur[-1].startswith("#"):
                tail.insert(0, cur.pop())
            files.append(cur)
            cur, cnt = tail, 0
        cur.append(text)
        cnt += 1 if is_data else 0
    if cur:
        files.append(cur)
    overflow = files[LAST - FIRST + 1:]
    files = files[:LAST - FIRST + 1]
    if "--dry" not in sys.argv:
        for old in glob.glob(os.path.join(SRC, "colloc_v121_verbs_*.tsv")):
            if mine_name(old):
                os.remove(old)
        for i, chunk in enumerate(files, FIRST):
            p = os.path.join(SRC, f"colloc_v121_verbs_{i}.tsv")
            with open(p, "w", encoding="utf-8", newline="\n") as f:
                f.write("# Addy IME v1.2.1 collocations: 異字同訓 verbs (し-の) + typical nouns (part %d)\n" % i)
                f.write("\n".join(chunk) + "\n")
    with open(os.path.join(HERE, "gen_report.txt"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(report) + "\n")
    kinds = {}
    for r in report:
        k = r.split("\t")[0] + "/" + r.split("\t")[1]
        kinds[k] = kinds.get(k, 0) + 1
    print("\n".join(stats))
    print(f"{n} data lines, {len(files)} files, overflow files {len(overflow)}, drops {kinds}")


if __name__ == "__main__":
    main()
