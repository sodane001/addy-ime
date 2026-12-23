"""Addy IME v1.2.3 collocation table: check the TSV sources and generate the two data files of the engine.

    python -I -X utf8 build_v123_colloc.py check <file.tsv> [more.tsv ...]
    python -I -X utf8 build_v123_colloc.py build <src/ime_core dir> <file.tsv> [more.tsv ...]

`check` always reads the files already in the table (colloc_v121_*.tsv and colloc_v123_*.tsv next to this script) as
well, so a new file is checked for conflicts with them; only problems of the files named on the command line are
printed. `build` writes CollocationData.inc (prefix rows, as in v1.2.1) and CollocationLemmaData.inc (lemma rows).

One collocation per line, TAB separated ('#' starts a comment line, blank lines are ignored):

    Ar  As  Br  Bs  [particles]  [dir]

    Ar         reading of the first word, Hiragana (は, けいひ, しゃしん)
    As         its spelling in this collocation (歯, 経費, 写真)
    Br / Bs    the second word, either
                 - a verb or い-adjective in its DICTIONARY FORM (とる / 撮る, かえる / 替える, あつい / 暑い):
                   v1.2.3 "lemma row" - the engine recognises every conjugated form by itself
                   (撮った, 撮って, 撮り直す, 撮れば, 撮ろう ...), or
                 - a reading PREFIX of 2+ Hiragana and the spelling that replaces it (せいさん / 精算, みが / 磨):
                   "prefix row", as in v1.2.1. Bs equal to Br keeps the word in Hiragana.
    particles  optional: the particles allowed between the two words, separated by '/', '-' = none
               (default: any of を が に で は も の と へ から まで より や, or nothing).
               v1.2.3: '*' in the list = the two words belong together wherever they stand in the same sentence
               (カメラ ... 撮る, ピアノ ... 弾く): use it only when the first word practically always means this spelling.
    dir        optional: A = only the first word is decided by this line, B = only the second, AB = both (default)

The engine applies a line while converting clause by clause:
    A: this clause reads Ar + particle and the NEXT clause starts with Br      -> write As
    B: the text converted so far ends with As + particle and this clause starts with Br -> write Bs + the rest
    v1.2.3, lemma rows only: the verb directly before the noun it modifies (泊まった|宿, 弾く|曲)
    v1.2.3, '*' rows: the partner anywhere else in the sentence

Lines of the v1.2.1 files whose Br / Bs happen to be a dictionary form (犬 + かう / 飼う) become lemma rows too.
"""
import bisect
import glob
import os
import sys

HERE = os.environ.get("ADDY_COLLOC_SRC") or os.path.dirname(os.path.abspath(__file__))  # G4: a copy run from a work folder
MOZC_DICT = os.path.normpath(os.path.join(HERE, "..", "..", "..", "v0.8.0", "dict", "mozc"))
ID_DEF = os.path.join(HERE, "mozc_oss", "id.def")
DEFAULT_PARTICLES = ["を", "が", "に", "で", "は", "も", "の", "と", "へ", "から", "まで", "より", "や"]
GODAN_ROW = {"く": "k", "ぐ": "g", "す": "s", "つ": "t", "ぬ": "n", "ぶ": "b", "む": "m", "る": "r", "う": "w"}


def is_hira(s):
    return bool(s) and all(("ぁ" <= c <= "ゖ") or c == "ー" for c in s)


def load_pos():
    """lid -> 'godan' | 'iku' | 'ichidan' | 'adj' for base forms."""
    kinds = {}
    with open(ID_DEF, encoding="utf-8") as f:
        for line in f:
            p = line.rstrip("\n").split(" ", 1)
            if len(p) != 2:
                continue
            c = p[1].split(",")
            if len(c) < 7:
                continue
            if c[0] == "動詞" and c[1] == "自立" and c[5] == "基本形":
                if c[4].startswith("一段"):
                    kinds[int(p[0])] = "ichidan"
                elif c[4].startswith("五段・カ行促音便"):
                    kinds[int(p[0])] = "iku"
                elif c[4].startswith("五段"):
                    kinds[int(p[0])] = "godan"
            elif c[0] == "形容詞" and c[1] == "自立" and c[5] == "基本形" and c[4].startswith("形容詞"):
                kinds[int(p[0])] = "adj"
    return kinds


def load_mozc():
    kinds = load_pos()
    by_reading, lemma = {}, {}
    for p in sorted(glob.glob(os.path.join(MOZC_DICT, "dictionary0*.txt"))):
        with open(p, encoding="utf-8") as f:
            for line in f:
                c = line.rstrip("\n").split("\t")
                if len(c) >= 5:
                    by_reading.setdefault(c[0], set()).add(c[4])
                    k = kinds.get(int(c[1]))
                    if k:
                        lemma.setdefault((c[0], c[4]), set()).add(k)
    return by_reading, sorted(by_reading), lemma


def lemma_class(br, bs, lemma, kana_ok=False):
    """(class char, stem reading, stem spelling) when Br / Bs is a dictionary form the engine can conjugate.
    v1.2.8 (G4): kana_ok = also a Kana-only B (もつれる / もつれる, つる / つる) whose Kana form is itself a Mozc verb /
    adjective; its stem spelling is the Kana stem, so the row conjugates and still writes Kana."""
    kinds = lemma.get((br, bs))
    if not kinds or len(br) < 2 or len(bs) < 2 or br[-1] != bs[-1] or (bs == br and not kana_ok):
        return None
    if bs == br and br in ("する", "くる"):
        return None  # サ変 / カ変: the Kana form is also 擦る / 繰る (godan) in Mozc, which would conjugate the wrong way
    last = br[-1]
    if "adj" in kinds and last == "い" and len(br) >= 3:
        return "i", br[:-1], bs[:-1]
    if "ichidan" in kinds and last == "る" and "godan" not in kinds:
        return "1", br[:-1], bs[:-1]
    if "iku" in kinds and last == "く":
        return "K", br[:-1], bs[:-1]
    if "godan" in kinds and last in GODAN_ROW and "ichidan" not in kinds:
        return GODAN_ROW[last], br[:-1], bs[:-1]
    return None


GODAN_ROWS = {"k": "かきくけこい", "K": "かきくけこっ", "g": "がぎぐげごい", "s": "さしすせそし", "t": "たちつてとっ",
              "n": "なにぬねのん", "b": "ばびぶべぼん", "m": "まみむめもん", "r": "らりるれろっ", "w": "わいうえおっ"}


def derive_lemma(br, bs, lemma):
    """A v1.2.1 prefix row that names a conjugated form or the stem of exactly one known verb / い-adjective
    (とっ / 撮っ -> 撮る, かえ / 替え -> 替える, あつ / 厚 -> 厚い): the lemma row the engine can conjugate itself."""
    t = 0  # the Hiragana tail that reading and spelling share
    while t < len(bs) and t < len(br) and bs[-1 - t] == br[-1 - t] and is_hira(bs[-1 - t]):
        t += 1
    for i in range(0, min(t, 3) + 1):  # i = Hiragana after the stem; the longest stem wins (押さえ is 押さえる, not 押す)
        found = set()
        sr, ss, tail = br[:len(br) - i], bs[:len(bs) - i], br[len(br) - i:]
        if not sr or not ss or is_hira(ss):
            continue
        lc = lemma_class(sr + "る", ss + "る", lemma)
        if lc and lc[0] == "1" and (not tail or tail[0] in "るたてなまよれらさずちと"):
            found.add(lc)
        lc = lemma_class(sr + "い", ss + "い", lemma)
        if lc and lc[0] == "i" and (not tail or tail[0] in "いくかけさそ"):
            found.add(lc)
        if tail:
            for cls, row in GODAN_ROWS.items():
                if tail[0] in row:
                    lc = lemma_class(sr + row[2], ss + row[2], lemma)
                    if lc and lc[0] == cls:
                        found.add(lc)
        if found:
            return found.pop() if len(found) == 1 else None
    return None


def load_excludes():
    """colloc_exclude_v123.txt: v1.2.3 rows that the measurements on the 30,000-sentence corpus rejected
    (Ar TAB As TAB Br TAB Bs [TAB # reason]). They are skipped wherever they stand in a colloc_v123 file."""
    out = set()
    p = os.environ.get("ADDY_COLLOC_EXCL") or os.path.join(HERE, "colloc_exclude_v123.txt")
    if os.path.exists(p):
        with open(p, encoding="utf-8-sig") as f:
            for line in f:
                c = [x.strip() for x in line.rstrip("\r\n").split("\t")]
                if len(c) >= 4 and not c[0].startswith("#"):
                    out.add(tuple(c[:4]))
    return out


KANA_STATS = {"new": 0, "conflict": 0, "listed": []}


def parse(paths, lemma, kana=False, block=None):
    """-> prefix rows, lemma rows, errors. A row = (ar, as, br, bs, particles tuple, dir, where[, class, sr, ss]).
    v1.2.8 (G4): kana = a Kana-only verb / adjective B becomes a lemma row too, unless the same pair already has a
    lemma row with another (Kanji) spelling of B (block: (ar, stem reading, class) -> stem spellings of the build
    without kana); then it stays the prefix row it was (the Kanji lemma row already conjugates)."""
    rows, lrows, errors = [], [], []
    seen, lseen = {}, {}
    excluded = load_excludes()
    for path in paths:
        new_format = os.path.basename(path).startswith(("colloc_v123", "colloc_v124", "colloc_v125", "colloc_v126", "colloc_v127", "colloc_v128", "colloc_v129"))
        with open(path, encoding="utf-8-sig") as f:
            for no, line in enumerate(f, 1):
                line = line.rstrip("\r\n")
                if not line.strip() or line.lstrip().startswith("#"):
                    continue
                c = [x.strip() for x in line.split("\t")]
                where = f"{os.path.basename(path)}:{no}"
                if len(c) < 4 or len(c) > 6:
                    errors.append(f"{where}: need 4-6 TAB separated fields, got {len(c)}: {line}")
                    continue
                ar, a_s, br, bs = c[:4]
                if new_format and (ar, a_s, br, bs) in excluded:
                    continue
                parts = c[4] if len(c) >= 5 and c[4] else ""
                direction = c[5].upper() if len(c) >= 6 and c[5] else "AB"
                if not is_hira(ar):
                    errors.append(f"{where}: Ar must be Hiragana: {ar}")
                    continue
                if not is_hira(br) or len(br) < 2:
                    errors.append(f"{where}: Br must be Hiragana, 2+ characters: {br}")
                    continue
                if not a_s or not bs or any(ch in a_s + bs for ch in " 　、。"):
                    errors.append(f"{where}: empty or malformed spelling: {a_s} / {bs}")
                    continue
                if direction not in ("A", "B", "AB"):
                    errors.append(f"{where}: dir must be A, B or AB: {direction}")
                    continue
                plist, bad = [], False
                if parts:
                    for p in parts.split("/"):
                        if p == "-":
                            plist.append("")
                        elif p == "*" and new_format:
                            plist.append("*")
                        elif is_hira(p) and len(p) <= 3:
                            plist.append(p)
                        else:
                            errors.append(f"{where}: bad particle '{p}'")
                            bad = True
                if bad:
                    continue
                if plist == ["*"]:
                    plist = DEFAULT_PARTICLES + ["", "*"]
                plist = tuple(plist)
                lc = lemma_class(br, bs, lemma)
                if not lc and not new_format:
                    lc = derive_lemma(br, bs, lemma)
                kana_conv = False  # (G4) a Kana row made a lemma row here: in a v1.2.3+ file it also stays the prefix row it was
                if not lc and kana and bs == br:
                    k = lemma_class(br, bs, lemma, kana_ok=True)
                    if k:
                        kk = (ar, k[1], k[0])
                        if block is not None and any(sp != k[2] for sp in block.get(kk, ())):
                            KANA_STATS["conflict"] += 1
                            KANA_STATS["listed"].append(("conflict", where, ar, a_s, br, sorted(block[kk])))
                        else:
                            lc = k
                            kana_conv = True
                            KANA_STATS["new"] += 1
                            KANA_STATS["listed"].append(("new", where, ar, a_s, br, direction))
                has_lemma = False  # this prefix row is also covered by a lemma row (which checks the conjugation)
                if lc:
                    key = (ar, lc[1], lc[0])
                    hits = lseen.setdefault(key, {})  # spelling of A -> (stem spelling of B, where, row index)
                    hit = hits.get(a_s)
                    other = next((h for h in hits.values() if h[0] != lc[2]), None)
                    if other or (hit and hit[0] != lc[2]):
                        # the same reading pair with another spelling of B
                        # (two v1.2.1 lines: the first one stays the lemma row; both stay prefix rows)
                        if new_format:
                            o = other or hit
                            errors.append(f"{where}: conflicts with {o[1]}: {ar}+{br} -> {a_s}/{bs} vs …/{o[0]}…")
                            continue
                    elif not hit:
                        # a new pair, or another spelling of A for the same B (ふすま / 襖 + 閉める): a row of its own
                        hits[a_s] = (lc[2], where, len(lrows))
                        lrows.append([ar, a_s, br, bs, plist, direction, where, lc[0], lc[1], lc[2]])
                        has_lemma = True
                    else:
                        has_lemma = True
                        # the same pair again (撮っ / 撮り / 撮る, or a v1.2.3 line): its particles / '*' / dir widen the row
                        old = lrows[hit[2]]
                        old[4] = merge_particles(old[4], plist)
                        if old[5] != direction:
                            old[5] = "AB"
                    if new_format and not kana_conv:
                        continue  # a v1.2.3 lemma row is only a lemma row
                plain = tuple(p for p in plist if p != "*")
                if set(plain) == set(DEFAULT_PARTICLES + [""]):
                    plain = ()  # the default set written out ('*' alone)
                key = (ar, br, plain)
                if key in seen and seen[key][0] != (a_s, bs):
                    errors.append(f"{where}: conflicts with {seen[key][1]}: {ar}+{br} -> {a_s}/{bs} vs {seen[key][0]}")
                    continue
                if key in seen:
                    old = rows[seen[key][2]]  # exact duplicate: only a new '*' or a wider dir is taken over
                    if new_format:
                        if "*" in plist and "*" not in old[4]:
                            old[4] = tuple(old[4] if old[4] else DEFAULT_PARTICLES + [""]) + ("*",)
                        if old[5] != direction:
                            old[5] = "AB"
                    continue
                seen[key] = ((a_s, bs), where, len(rows))
                rows.append([ar, a_s, br, bs, plist, direction, where, has_lemma])
    return rows, lrows, errors


def merge_particles(a, b):
    """Union of two particle lists; an empty list means the default set (anything)."""
    star = "*" in a or "*" in b
    if not a or not b:
        return tuple(DEFAULT_PARTICLES + ["", "*"]) if star else ()
    out = list(a)
    for p in b:
        if p not in out:
            out.append(p)
    return tuple(out)


def check_dict(rows, lrows, by_reading, readings, only):
    warnings = []
    for ar, a_s, br, bs, _plist, _d, where, _lem in rows:
        if only and where.split(":")[0] not in only:
            continue
        if a_s != ar and a_s not in by_reading.get(ar, ()):
            warnings.append(f"{where}: '{a_s}' is not a dictionary spelling of '{ar}'")
        if bs != br:
            ok = False
            i = bisect.bisect_left(readings, br)
            while i < len(readings) and readings[i].startswith(br):
                tail = readings[i][len(br):]
                for s in by_reading[readings[i]]:
                    if s.startswith(bs) and (not tail or s.endswith(tail) or len(s) > len(bs)):
                        ok = True
                        break
                if ok:
                    break
                i += 1
            if not ok:
                warnings.append(f"{where}: no dictionary word reading '{br}…' is spelled '{bs}…'")
            elif (where.startswith(("colloc_v123", "colloc_v124", "colloc_v125", "colloc_v126", "colloc_v127", "colloc_v128", "colloc_v129")) and br[-1] == bs[-1] and br[-1] in "うくぐすつぬぶむるい"
                  and len(bs) >= 2 and not is_hira(bs[0])):
                warnings.append(f"{where}: '{br} / {bs}' looks like a dictionary form but is not a known verb / adjective: "
                                f"kept as a PREFIX row (matches only readings that start with '{br}')")
    for r in lrows:
        ar, a_s, where = r[0], r[1], r[6]
        if only and where.split(":")[0] not in only:
            continue
        if a_s != ar and a_s not in by_reading.get(ar, ()):
            warnings.append(f"{where}: '{a_s}' is not a dictionary spelling of '{ar}'")
    return warnings


def esc(s):
    return s.replace("\\", "\\\\").replace('"', '\\"')


def existing_sources():
    return sorted(glob.glob(os.path.join(HERE, "colloc_v121_*.tsv"))) + sorted(glob.glob(os.path.join(HERE, "colloc_v123_*.tsv"))) + sorted(glob.glob(os.path.join(HERE, "colloc_v124_*.tsv"))) + sorted(glob.glob(os.path.join(HERE, "colloc_v125_*.tsv"))) + sorted(glob.glob(os.path.join(HERE, "colloc_v126_*.tsv"))) + sorted(glob.glob(os.path.join(HERE, "colloc_v127_*.tsv"))) + sorted(glob.glob(os.path.join(HERE, "colloc_v128_*.tsv")))


def main():
    if len(sys.argv) < 3 or sys.argv[1] not in ("check", "build"):
        print(__doc__)
        return 2
    mode = sys.argv[1]
    by_reading, readings, lemma = load_mozc()
    if mode == "check":
        named = [os.path.abspath(p) for p in sys.argv[2:]]
        paths = [p for p in existing_sources() if os.path.abspath(p) not in named] + named
        only = {os.path.basename(p) for p in named}
        rows, lrows, errors = parse(paths, lemma)
        errors = [e for e in errors if e.split(":")[0] in only]
        for e in errors:
            print("ERROR", e)
        warnings = check_dict(rows, lrows, by_reading, readings, only)
        for w in warnings:
            print("WARN ", w)
        n_prefix = sum(1 for r in rows if r[6].split(":")[0] in only)
        n_lemma = sum(1 for r in lrows if r[6].split(":")[0] in only)
        print(f"{n_prefix} prefix rows, {n_lemma} lemma rows, {len(errors)} errors, {len(warnings)} warnings")
        return 1 if errors else 0
    out_dir = sys.argv[2]
    paths = sys.argv[3:]
    if os.environ.get("ADDY_KANA_LEMMA", "1") != "0":
        _r, base_lrows, _e = parse(paths, lemma)
        block = {}
        for r in base_lrows:
            block.setdefault((r[0], r[8], r[7]), set()).add(r[9])
        rows, lrows, errors = parse(paths, lemma, kana=True, block=block)
        print(f"kana lemma rows: {KANA_STATS['new']} new, {KANA_STATS['conflict']} kept as prefix rows (a Kanji lemma row exists)")
        rep = os.environ.get("ADDY_KANA_REPORT")
        if rep:
            with open(rep, "w", encoding="utf-8", newline="\n") as f:
                for t in KANA_STATS["listed"]:
                    f.write("\t".join(str(x) for x in t) + "\n")
    else:
        rows, lrows, errors = parse(paths, lemma)
    for e in errors:
        print("ERROR", e)
    print(f"{len(rows)} prefix rows, {len(lrows)} lemma rows, {len(errors)} errors")
    if errors:
        return 1
    dmap = {"A": 1, "B": 2, "AB": 3}
    with open(os.path.join(out_dir, "CollocationData.inc"), "w", encoding="utf-8", newline="\n") as f:
        f.write("// Generated by dict/src/build_v123_colloc.py from dict/src/colloc_v12*_*.tsv. Do not edit.\n")
        f.write("// { reading A, spelling A, reading prefix B, spelling prefix B, particles ('/'-separated, \"\" = default), dir }\n")
        f.write("// dir: 1 = decides A, 2 = decides B, +4 = a lemma row covers this pair too (no relaxed particles here),\n")
        f.write("//      +8 = v1.2.3 row (sentence scope only where the row says '*', not by the v1.2.1 topic forms)\n")
        for ar, a_s, br, bs, plist, direction, where, has_lemma in rows:
            parts = "/".join(p if p else "-" for p in plist)
            flags = dmap[direction] + (4 if has_lemma else 0) + (8 if where.startswith(("colloc_v123", "colloc_v124", "colloc_v125", "colloc_v126", "colloc_v127", "colloc_v128", "colloc_v129")) else 0)
            f.write(f'{{ L"{esc(ar)}", L"{esc(a_s)}", L"{esc(br)}", L"{esc(bs)}", L"{esc(parts)}", {flags} }},\n')
    with open(os.path.join(out_dir, "CollocationLemmaData.inc"), "w", encoding="utf-8", newline="\n") as f:
        f.write("// Generated by dict/src/build_v123_colloc.py from dict/src/colloc_v12*_*.tsv. Do not edit.\n")
        f.write("// { reading A, spelling A, stem reading B, stem spelling B, particles, dir, conjugation class }\n")
        for ar, a_s, _br, _bs, plist, direction, _where, klass, sr, ss in lrows:
            parts = "/".join(p if p else "-" for p in plist)
            f.write(f'{{ L"{esc(ar)}", L"{esc(a_s)}", L"{esc(sr)}", L"{esc(ss)}", L"{esc(parts)}", {dmap[direction]}, L\'{klass}\' }},\n')
    print("wrote CollocationData.inc and CollocationLemmaData.inc in", out_dir)
    return 0


if __name__ == "__main__":
    sys.exit(main())
