"""Expand compact collocation specs (spec_*.txt in this folder) into colloc_v121_verbs_N.tsv.

Spec syntax
    # comment
    >> Br:Bs [Br:Bs ...] TYPE [p=を/が/-] [d=A|B|AB] [x=ら,ろ] [o=っ,る]
    よみ=表記 よみ=表記 ...            (noun lines, until the next '>>' block; several '>>' lines may share nouns)

TYPE  f = the pairs are used as they are
      k g s t n b m r w = godan row: each pair is a stem, expanded with the row's endings
      i = ichidan with a one-kana stem (みる): endings る た て ま な れ よ ら
      a = adjective stem: endings い く かっ けれ さ す そ
"""
import glob
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT_DIR = sys.argv[1]
MAX_LINES = 600
DEFAULT_PARTICLES = ["を", "が", "に", "で", "は", "も", "の", "と", "へ", "から", "まで", "より", "や", ""]

ENDINGS = {
    "k": ["い", "く", "き", "か", "け", "こ"],
    "g": ["い", "ぐ", "ぎ", "が", "げ", "ご"],
    "s": ["し", "す", "さ", "せ", "そ"],
    "t": ["っ", "つ", "ち", "た", "て", "と"],
    "n": ["ん", "ぬ", "に", "な", "ね", "の"],
    "b": ["ん", "ぶ", "び", "ば", "べ", "ぼ"],
    "m": ["ん", "む", "み", "ま", "め", "も"],
    "r": ["っ", "る", "り", "ら", "れ", "ろ"],
    "w": ["っ", "う", "い", "わ", "え", "お"],
    "i": ["る", "た", "て", "ま", "な", "れ", "よ", "ら"],
    "a": ["い", "く", "かっ", "けれ", "さ", "す", "そ"],
}


def is_hira(s):
    return bool(s) and all(("ぁ" <= c <= "ゖ") or c == "ー" for c in s)


def parse_header(line, where):
    toks = line[2:].split()
    pairs, typ, parts, direction, excl, only = [], None, "", "", set(), None
    for t in toks:
        if t.startswith("p="):
            parts = t[2:]
        elif t.startswith("d="):
            direction = t[2:]
        elif t.startswith("x="):
            excl = set(t[2:].split(","))
        elif t.startswith("o="):
            only = t[2:].split(",")
        elif ":" in t:
            a, b = t.split(":")
            pairs.append((a, b))
        elif t in ENDINGS or t == "f":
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
            ends = only if only is not None else [e for e in ENDINGS[typ] if e not in excl]
            for e in ends:
                out.append((br + e, bs + e))
    for br, bs in out:
        if not is_hira(br) or len(br) < 2:
            raise SystemExit(f"{where}: bad Br {br}")
    return out, parts, direction


def main():
    lines_out = []      # (text, is_data)
    seen = {}           # (ar, br, parts) -> (as, bs, where)
    by_pair = {}        # (ar, br) -> list of (particle set, as, bs, where)
    problems = []
    n_data = 0
    for path in sorted(glob.glob(os.path.join(HERE, "spec_*.txt"))):
        headers, pending_comment = [], []
        fresh = False   # True right after a header run: next '>>' continues the run until nouns are seen
        with open(path, encoding="utf-8") as f:
            for no, raw in enumerate(f, 1):
                line = raw.strip()
                where = f"{os.path.basename(path)}:{no}"
                if not line:
                    continue
                if line.startswith("#"):
                    lines_out.append((line, False))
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
                    if not is_hira(ar):
                        raise SystemExit(f"{where}: noun reading not hiragana: {tok}")
                    for pairs, parts, direction, _h in headers:
                        pset = frozenset(DEFAULT_PARTICLES if not parts else ["" if p == "-" else p for p in parts.split("/")])
                        for br, bs in pairs:
                            key = (ar, br, parts)
                            if key in seen:
                                if seen[key][:2] != (a_s, bs):
                                    problems.append(f"CONFLICT {where}: {ar}+{br} [{parts}] {a_s}/{bs} vs {seen[key]}")
                                continue
                            for ps, a2, b2, w2 in by_pair.get((ar, br), []):
                                if (a2, b2) != (a_s, bs) and ps & pset:
                                    problems.append(f"OVERLAP {where}: {ar}+{br} [{parts}] {a_s}/{bs} vs {a2}/{b2} at {w2}")
                            seen[key] = (a_s, bs, where)
                            by_pair.setdefault((ar, br), []).append((pset, a_s, bs, where))
                            cols = [ar, a_s, br, bs]
                            if parts or direction:
                                cols.append(parts)
                            if direction:
                                cols.append(direction)
                            lines_out.append(("\t".join(cols), True))
                            n_data += 1
    # nested prefixes for the same noun that disagree (うつ->打つ vs うつし->写し) are ambiguous for the engine
    per_noun = {}
    for (ar, br), lst in by_pair.items():
        per_noun.setdefault(ar, []).append((br, lst))
    for ar, items in per_noun.items():
        for br1, l1 in items:
            for br2, l2 in items:
                if len(br2) > len(br1) and br2.startswith(br1):
                    for ps1, a1, b1, w1 in l1:
                        for ps2, a2, b2, w2 in l2:
                            if ps1 & ps2 and (a1 != a2 or not b2.startswith(b1)):
                                problems.append(f"NEST {ar}: {br1}->{a1}/{b1} ({w1}) vs {br2}->{a2}/{b2} ({w2})")
    for old in glob.glob(os.path.join(OUT_DIR, "colloc_v121_verbs_*.tsv")):
        os.remove(old)
    files, cur, cnt = [], [], 0
    for text, is_data in lines_out:
        if is_data and cnt >= MAX_LINES:
            # carry a trailing comment over to the next file
            tail = []
            while cur and cur[-1].startswith("#"):
                tail.insert(0, cur.pop())
            files.append(cur)
            cur, cnt = tail, 0
        cur.append(text)
        cnt += 1 if is_data else 0
    if cur:
        files.append(cur)
    for i, chunk in enumerate(files, 1):
        p = os.path.join(OUT_DIR, f"colloc_v121_verbs_{i}.tsv")
        with open(p, "w", encoding="utf-8", newline="\n") as f:
            f.write("# Addy IME v1.2.1 collocations: 異字同訓 verbs/adjectives + typical nouns (part %d)\n" % i)
            f.write("\n".join(chunk) + "\n")
    with open(os.path.join(HERE, "gen_report.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(problems) + "\n")
        f.write(f"{n_data} data lines, {len(files)} files, {len(problems)} problems\n")
    print(n_data, len(files), len(problems))


if __name__ == "__main__":
    main()
