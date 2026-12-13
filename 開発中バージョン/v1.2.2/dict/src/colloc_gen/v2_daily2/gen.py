# -*- coding: utf-8 -*-
"""Expand p*.dsl in this folder into colloc_v121_daily_8.tsv .. colloc_v121_daily_16.tsv (ONLY those names).

DSL
    # comment                      -> section comment in the output (a file break may happen before it)
    $name := item; item; ...       -> group of items, used as  $name  or  $name@を/に  (particles for items without)
    Ar As [| Ar As ...]: item; item; ...
    item:  Br[=Bs][:suf,suf,%macro][@particles][!dir]
           no '=' -> Bs = Br and dir = A
           %macro -> conjugation suffixes; a one-kana stem gets the long, safe forms
kill.txt   "Ar Br" drops a row, "Ar Br @parts" replaces its particles, "Ar *" drops the whole word
"""
import glob
import math
import os

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = r"D:\自作ソフト\Addy IME\開発中バージョン\v1.2.1\dict\src"
FIRST, LAST = 8, 16
DEFAULT = ["を", "が", "に", "で", "は", "も", "の", "と", "へ", "から", "まで", "より", "や", ""]
LONG = {
    "%ku": "い,く,き,か,け", "%gu": "い,ぐ,ぎ,が,げ", "%su": "し,す,さ,せ", "%tu": "っ,つ,ち,た,て",
    "%mu": "ん,む,み,ま,め", "%bu": "ん,ぶ,び,ば,べ", "%ru": "っ,る,り,ら,れ", "%u": "っ,う,い,わ,え",
    "%1": "る,て,た,ま,な", "%i": "い,く,か,さ,す",
}
ONE = {
    "%ku": "いて,いた,きま,きた,かな", "%gu": "いで,いだ,ぎま,ぎた,がな", "%su": "して,した,しま,さな",
    "%tu": "って,った,ちま,たな", "%mu": "んで,んだ,みま,みた,まな", "%bu": "んで,んだ,びま,ばな",
    "%ru": "って,った,りま,りた,らな", "%u": "って,った,う,いま,いたい,いに,わな",
    "%1": "る,て,た,ま,ない", "%i": "い,く,か,さ,す",
}
ADJ_OK = {"こい", "よい", "いい", "ない"}
NOHOMO = set("こめ さかな にく たまご やさい こな なべ ひゃっきん くすり ねつ きず あせ なみだ かお のど おなか まど にわ はたけ いちば "
             "くつ かぎ かばん ひも はこ たな つくえ いす かべ やね はしら おゆ".split())


def is_hira(s):
    return bool(s) and all(("ぁ" <= c <= "ゖ") or c == "ー" for c in s)


def pset(parts):
    if not parts:
        return set(DEFAULT)
    return set("" if p == "-" else p for p in parts.split("/"))


def lengthen(r, s, problems, where):
    if len(r) != 2 or r[-1] != s[-1] or r[-1] not in "っんい" or r in ADJ_OK:
        return [(r, s)]
    if r[-1] == "っ":
        return [(r + "て", s + "て"), (r + "た", s + "た")]
    if r[-1] == "ん":
        return [(r + "で", s + "で"), (r + "だ", s + "だ")]
    if s == r:
        return [(r + "て", s + "て"), (r + "た", s + "た")]
    problems.append(f"{where}: SHORT-I {r}->{s} (write the full form)")
    return []


def load_existing():
    mine = {f"colloc_v121_daily_{n}.tsv" for n in range(FIRST, LAST + 1)}
    ex = {}
    for path in sorted(glob.glob(os.path.join(SRC, "colloc_v121_*.tsv"))):
        base = os.path.basename(path)
        if base in mine:
            continue
        with open(path, encoding="utf-8") as f:
            for no, line in enumerate(f, 1):
                line = line.rstrip("\r\n")
                if not line.strip() or line.lstrip().startswith("#"):
                    continue
                c = [x.strip() for x in line.split("\t")]
                if len(c) < 4:
                    continue
                parts = c[4] if len(c) >= 5 else ""
                d = c[5].upper() if len(c) >= 6 and c[5] else "AB"
                ex.setdefault(c[0], []).append((c[1], c[2], c[3], pset(parts), d, f"{base}:{no}"))
    return ex


def expand(item, groups, problems, where, depth=0):
    if not item.startswith("$"):
        return [item]
    gname, gparts = (item.split("@", 1) + [""])[:2]
    gname, gparts = gname.strip(), gparts.strip()
    if gname not in groups or depth > 5:
        problems.append(f"{where}: unknown group {gname}")
        return []
    out = []
    for gi in groups[gname]:
        if gi.startswith("$"):
            if "@" not in gi and gparts:
                gi = gi + "@" + gparts
            out.extend(expand(gi, groups, problems, where, depth + 1))
        elif "@" in gi or not gparts:
            out.append(gi)
        else:
            base, bang, dd = gi.partition("!")
            out.append(base + "@" + gparts + (("!" + dd) if bang else ""))
    return out


def main():
    ex = load_existing()
    kills = {}
    kp = os.path.join(HERE, "kill.txt")
    if os.path.exists(kp):
        with open(kp, encoding="utf-8") as f:
            for line in f:
                c = line.split()
                if len(c) >= 2 and not line.startswith("#"):
                    kills[(c[0], c[1])] = c[2][1:] if len(c) >= 3 else None
    groups = {}
    out_lines, problems, dropped = [], [], []
    rows, seen = [], {}
    by_ar = {}
    dup_ex = 0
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
                if line.startswith("$"):
                    name, body = line.split(":=", 1)
                    groups[name.strip()] = [x.strip() for x in body.split(";") if x.strip()]
                    continue
                if ":" not in line:
                    problems.append(f"{where}: no head: {line[:40]}")
                    continue
                head, body = line.split(":", 1)
                heads = []
                for h in head.split("|"):
                    hp = h.split()
                    if len(hp) != 2 or not is_hira(hp[0]):
                        problems.append(f"{where}: bad head: {h}")
                        continue
                    heads.append(hp)
                items = []
                for item in body.split(";"):
                    item = item.strip()
                    if item:
                        items.extend(expand(item, groups, problems, where))
                for ar, a_s in heads:
                    if (ar, "*") in kills:
                        continue
                    for item in items:
                        d = None
                        if "!" in item:
                            item, d = item.split("!", 1)
                            d = d.strip().upper()
                        item_parts = ""
                        if "@" in item:
                            item, item_parts = item.split("@", 1)
                            item_parts = item_parts.strip()
                        sufspec = None
                        if ":" in item:
                            item, sufspec = item.split(":", 1)
                        if "=" in item:
                            br, bs = [x.strip() for x in item.split("=", 1)]
                            if d is None:
                                d = "AB"
                        else:
                            br = bs = item.strip()
                            if d is None:
                                d = "A"
                        sufs = [""]
                        if sufspec is not None:
                            sufs = []
                            for tok in sufspec.split(","):
                                tok = tok.strip()
                                if tok.startswith("%"):
                                    table = ONE if len(br) == 1 else LONG
                                    if tok not in table:
                                        problems.append(f"{where}: unknown macro {tok}")
                                        continue
                                    sufs.extend(table[tok].split(","))
                                else:
                                    sufs.append(tok)
                        pairs = []
                        for suf in sufs:
                            pairs.extend(lengthen(br + suf, bs + suf, problems, where))
                        for r, s in pairs:
                            parts = item_parts
                            if (ar, r) in kills:
                                if kills[(ar, r)] is None:
                                    continue
                                parts = kills[(ar, r)]
                            # words without a real homophone: a Hiragana-only or Katakana partner decides nothing
                            if ar in NOHOMO and (d == "A" or all("ァ" <= ch <= "ヶ" or ch == "ー" for ch in s)):
                                continue
                            if not is_hira(r) or len(r) < 2:
                                problems.append(f"{where}: bad Br '{r}' ({ar})")
                                continue
                            if not s or any(ch in a_s + s for ch in " 　、。$%@!=;:"):
                                problems.append(f"{where}: bad spelling '{s}'")
                                continue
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
                                continue
                            bad = False
                            for p in (parts.split("/") if parts else []):
                                if p != "-" and not (is_hira(p) and len(p) <= 3):
                                    problems.append(f"{where}: bad particle '{p}'")
                                    bad = True
                            if bad:
                                continue
                            ps = pset(parts)
                            drop = None
                            dup = False
                            for eas, ebr, ebs, eps, ed, ew in ex.get(ar, ()):
                                if ebr == r:
                                    if (eas, ebs) != (a_s, s):
                                        drop = f"CONFLICT-EX {ar}+{r}: mine {a_s}/{s} vs {eas}/{ebs} [{ew}]"
                                        break
                                    if ps <= eps:
                                        dup = True
                                elif (ebr.startswith(r) or r.startswith(ebr)) and (ps & eps):
                                    if eas != a_s:
                                        drop = f"OVERLAP-EX {ar}: mine {a_s}+{r} vs {eas}+{ebr} [{ew}]"
                                        break
                                    if d != "A" and ed != "A":
                                        sh, lg = ((r, s), (ebr, ebs)) if len(r) < len(ebr) else ((ebr, ebs), (r, s))
                                        if not lg[1].startswith(sh[1]):
                                            drop = f"OVERLAP-EX-B {ar}/{a_s}: mine {r}->{s} vs {ebr}->{ebs} [{ew}]"
                                            break
                            if drop:
                                dropped.append(f"{where}: {drop}")
                                continue
                            if dup:
                                dup_ex += 1
                                continue
                            key2 = (ar, r)
                            if key2 in seen and seen[key2][0] != (a_s, s):
                                dropped.append(f"{where}: CONFLICT-ME {ar}+{r}: {a_s}/{s} vs {seen[key2]}")
                                continue
                            key3 = (ar, r, parts)
                            if key3 in seen:
                                continue
                            clash = None
                            for o in by_ar.get(ar, ()):
                                if o[2] == r:
                                    continue
                                if not (o[2].startswith(r) or r.startswith(o[2])):
                                    continue
                                if not (pset(o[4]) & ps):
                                    continue
                                if o[1] != a_s:
                                    clash = f"OVERLAP-ME-A {ar}: {a_s}+{r}({parts}) vs {o[1]}+{o[2]}({o[4]}) [{o[6]}]"
                                    break
                                if d != "A" and o[5] != "A":
                                    sh, lg = ((r, s), (o[2], o[3])) if len(r) < len(o[2]) else ((o[2], o[3]), (r, s))
                                    if not lg[1].startswith(sh[1]):
                                        clash = f"OVERLAP-ME-B {ar}/{a_s}: {r}->{s} vs {o[2]}->{o[3]} [{o[6]}]"
                                        break
                            if clash:
                                dropped.append(f"{where}: {clash}")
                                continue
                            seen.setdefault(key2, ((a_s, s), where))
                            seen[key3] = ((a_s, s), where)
                            row = (ar, a_s, r, s, parts, d, where)
                            rows.append(row)
                            by_ar.setdefault(ar, []).append(row)
                            out_lines.append(("r", row))
    # ---- write (only my own file names)
    for n in range(FIRST, LAST + 1):
        p = os.path.join(SRC, f"colloc_v121_daily_{n}.tsv")
        if os.path.exists(p):
            os.remove(p)
    nfiles = LAST - FIRST + 1
    target = max(480, math.ceil(len(rows) / nfiles))
    # drop section comments that ended up with no rows
    cleaned = []
    for i, (kind, v) in enumerate(out_lines):
        if kind == "#" and (i + 1 >= len(out_lines) or out_lines[i + 1][0] == "#"):
            continue
        cleaned.append((kind, v))
    files, cur, cnt = [], [], 0
    for kind, v in cleaned:
        left = len(rows) - sum(sum(1 for x in fl if not x.startswith("#")) for fl in files)
        target = left / (nfiles - len(files))
        if kind == "#" and cnt >= target - 50 and len(files) < nfiles - 1:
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
    for i, lines in enumerate(files):
        n = FIRST + i
        name = os.path.join(SRC, f"colloc_v121_daily_{n}.tsv")
        with open(name, "w", encoding="utf-8", newline="\n") as f:
            f.write("# Addy IME v1.2.1 collocations: everyday short nouns with homophones (daily life) - part %d\n" % n)
            f.write("# Ar\tAs\tBr\tBs\t[particles]\t[dir]\n")
            f.write("\n".join(lines) + "\n")
        names.append((os.path.basename(name), sum(1 for x in lines if not x.startswith("#"))))
    with open(os.path.join(HERE, "report.txt"), "w", encoding="utf-8") as f:
        for p in problems:
            f.write("PROBLEM " + p + "\n")
        for p in dropped:
            f.write("DROPPED " + p + "\n")
    short = {}
    for ar, a_s, r, s, parts, d, where in rows:
        if len(r) == 2 and s != r and d != "A" and not where.startswith("p01_"):
            short.setdefault(f"{r}={s}", []).append(f"{a_s}{parts}")
    with open(os.path.join(HERE, "short2.txt"), "w", encoding="utf-8") as f:
        for k in sorted(short):
            f.write(k + "\t" + " ".join(short[k]) + "\n")
    stat = {}
    for row in rows:
        stat[(row[0], row[1])] = stat.get((row[0], row[1]), 0) + 1
    with open(os.path.join(HERE, "stat.txt"), "w", encoding="utf-8") as f:
        for (ar, a_s), n in stat.items():
            f.write(f"{ar}\t{a_s}\t{n}\n")
    kinds = {}
    for p in dropped:
        k = p.split(": ", 1)[1].split(" ", 1)[0]
        kinds[k] = kinds.get(k, 0) + 1
    print(f"rows={len(rows)} problems={len(problems)} dropped={len(dropped)} {kinds} dup_existing={dup_ex} short2={len(short)}")
    for name, n in names:
        print(name, n)
    for p in problems[:40]:
        print("PROBLEM", p)
    for p in dropped:
        if "-ME" in p:
            print("DROPPED", p)


main()
