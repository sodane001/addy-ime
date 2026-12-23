"""Addy IME v1.2.1 collocation table: check the TSV sources and generate src/ime_core/CollocationData.inc.

    python -I -X utf8 build_v121_colloc.py check <file.tsv> [more.tsv ...]
    python -I -X utf8 build_v121_colloc.py build <out.inc> <file.tsv> [more.tsv ...]

One collocation per line, TAB separated ('#' starts a comment line, blank lines are ignored):

    Ar  As  Br  Bs  [particles]  [dir]

    Ar         reading of the first word, Hiragana (は, けいひ, こうざ)
    As         its spelling in this collocation (歯, 経費, 口座)
    Br         reading PREFIX of the second word, Hiragana, at least 2 characters (みが, せいさん, ひら)
    Bs         the spelling that replaces that prefix (磨, 精算, 開); equal to Br when the word stays in Hiragana
    particles  optional: the particles allowed between the two words, separated by '/', '-' = none
               (default: any of を が に で は も の と へ から まで より や, or nothing)
    dir        optional: A = only the first word is decided by this line, B = only the second, AB = both (default)

Meaning: "As <particle> Bs…" is what a Japanese writer means when the two readings occur together:
    は  歯  みが  磨            はをみがいた -> 歯を磨いた
    けいひ  経費  せいさん  精算      けいひをせいさんする -> 経費を精算する
    あせ  汗  かい  かい    を  B    あせをかいた -> 汗をかいた (the verb stays in Hiragana)
The engine applies a line in two ways while converting clause by clause:
    A: this clause reads Ar + particle and the NEXT clause starts with Br      -> write As
    B: the text converted so far ends with As + particle and this clause starts with Br -> write Bs + the rest

The check verifies the form of every line and, against the Mozc dictionary, that As is a spelling of Ar and that some
word whose reading starts with Br is spelled starting with Bs (catches typos in readings).
"""
import bisect
import glob
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
MOZC_DICT = os.path.normpath(os.path.join(HERE, "..", "..", "..", "v0.8.0", "dict", "mozc"))
DEFAULT_PARTICLES = ["を", "が", "に", "で", "は", "も", "の", "と", "へ", "から", "まで", "より", "や"]


def is_hira(s):
    return bool(s) and all(("ぁ" <= c <= "ゖ") or c == "ー" for c in s)


def load_mozc():
    by_reading = {}
    for p in sorted(glob.glob(os.path.join(MOZC_DICT, "dictionary0*.txt"))):
        with open(p, encoding="utf-8") as f:
            for line in f:
                c = line.rstrip("\n").split("\t")
                if len(c) >= 5:
                    by_reading.setdefault(c[0], set()).add(c[4])
    return by_reading, sorted(by_reading)


def parse(paths):
    rows, errors = [], []
    seen = {}
    for path in paths:
        with open(path, encoding="utf-8") as f:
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
                plist = []
                if parts:
                    for p in parts.split("/"):
                        if p == "-":
                            plist.append("")
                        elif is_hira(p) and len(p) <= 3:
                            plist.append(p)
                        else:
                            errors.append(f"{where}: bad particle '{p}'")
                key = (ar, br, tuple(plist))
                if key in seen and seen[key][0] != (a_s, bs):
                    # the same pair of readings mapped to two spellings: only legal when the particles differ
                    errors.append(f"{where}: conflicts with {seen[key][1]}: {ar}+{br} -> {a_s}/{bs} vs {seen[key][0]}")
                    continue
                if key in seen:
                    continue  # exact duplicate
                seen[key] = ((a_s, bs), where)
                rows.append((ar, a_s, br, bs, plist, direction, where))
    return rows, errors


def check_dict(rows):
    by_reading, readings = load_mozc()
    warnings = []
    for ar, a_s, br, bs, _plist, _d, where in rows:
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
    return warnings


def esc(s):
    return s.replace("\\", "\\\\").replace('"', '\\"')


def main():
    if len(sys.argv) < 3 or sys.argv[1] not in ("check", "build"):
        print(__doc__)
        return 2
    mode = sys.argv[1]
    out = sys.argv[2] if mode == "build" else None
    paths = sys.argv[3:] if mode == "build" else sys.argv[2:]
    rows, errors = parse(paths)
    for e in errors:
        print("ERROR", e)
    warnings = check_dict(rows) if mode == "check" or "--strict" in sys.argv else []
    for w in warnings:
        print("WARN ", w)
    print(f"{len(rows)} collocations, {len(errors)} errors, {len(warnings)} warnings")
    if mode == "check":
        return 1 if errors else 0
    if errors:
        return 1
    with open(out, "w", encoding="utf-8", newline="\n") as f:
        f.write("// Generated by dict/src/build_v121_colloc.py from dict/src/colloc_v121_*.tsv. Do not edit.\n")
        f.write("// { reading A, spelling A, reading prefix B, spelling prefix B, particles ('/'-separated, \"\" = default), dir }\n")
        for ar, a_s, br, bs, plist, direction, _where in rows:
            parts = "/".join(p if p else "-" for p in plist)
            d = {"A": 1, "B": 2, "AB": 3}[direction]
            f.write(f'{{ L"{esc(ar)}", L"{esc(a_s)}", L"{esc(br)}", L"{esc(bs)}", L"{esc(parts)}", {d} }},\n')
    print("wrote", out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
