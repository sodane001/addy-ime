"""Expand the compact collocation DSL (nouns/dsl/*.txt) into colloc_v121_nouns_N.tsv files.

DSL (one logical entry per line; '#' comment lines are copied through):
    A <Ar> <As> [p=<particles>] [d=<dir>] : item item ...   homophone FIRST, items are the second word
    B <Br> <Bs> [p=<particles>] [d=<dir>] : item item ...   homophone SECOND, items are the first word
item = reading[/spelling[/particles[/dir]]]   (particles comma separated, '-' = none; spelling empty = reading)
       @macro[/particles[/dir]]               (only in A lines)
When the item's spelling equals its reading and no dir is given, dir defaults to the homophone side (A or B).
"""
import glob
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT_DIR = sys.argv[1]
MAX_LINES = 600
DEFAULT = ["を", "が", "に", "で", "は", "も", "の", "と", "へ", "から", "まで", "より", "や", ""]

MACROS = {
    "suru": "する した して しま しな され させ しよ すれ せず",
    "aru": "ある あり あっ あれ",
    "nai": "ない なか なく なけ",
    "naru": "なる なり なっ なら なれ なろ",
    "dekiru": "でき",
    "deru": "でる/出る でた/出た でて/出て でな/出な でま/出ま",
    "dasu": "だす/出す だし/出し ださ/出さ だせ/出せ だそ/出そ",
    "miru": "みる/見る みた/見た みて/見て みま/見ま みな/見な",
    "kuru": "くる/来る きた/来た きて/来て こな/来な きま/来ま",
    "iku": "いく/行く いっ/行っ いき/行き いか/行か いけ/行け いこ/行こ",
    "toru": "とる/取る とっ/取っ とり/取り とら/取ら とれ/取れ とろ/取ろ",
    "eru": "える/得る えた/得た えて/得て えな/得な えま/得ま",
    "motsu": "もつ/持つ もって/持って もった/持った もち/持ち もた/持た もて/持て",
    "kaku": "かく/書く かい/書い かき/書き かこ/書こ",
    "yomu": "よむ/読む よん/読ん よみ/読み よま/読ま よめ/読め",
    "kiku": "きく/聞く きい/聞い きき/聞き きか/聞か きけ/聞け",
    "kiku2": "きく/効く きい/効い きき/効き きか/効か",
    "oku": "おく/置く おい/置い おき/置き おか/置か おけ/置け",
    "kau": "かう/買う かっ/買っ かい/買い かわ/買わ かえ/買え",
    "uru": "うる/売る うっ/売っ うり/売り うら/売ら うれ/売れ",
    "noru": "のる/乗る のっ/乗っ のり/乗り のら/乗ら のれ/乗れ",
    "kiru": "きる/切る きっ/切っ きり/切り きら/切ら",
    "heru": "へる/減る へっ/減っ へり/減り へら/減ら",
    "shimesu": "しめす/示す しめし/示し しめさ/示さ しめせ/示せ",
    "tsukau": "つかう/使う つかっ/使っ つかい/使い つかわ/使わ つかえ/使え",
    "okuru": "おくる/送る おくっ/送っ おくり/送り おくら/送ら おくれ/送れ",
    "shiru": "しる/知る しっ/知っ しり/知り しら/知ら",
    "iu": "いう/言う いっ/言っ いい/言い いわ/言わ いえ/言え",
    "hairu": "はいる/入る はいっ/入っ はいり/入り はいら/入ら はいれ/入れ",
    "nomu": "のむ/飲む のん/飲ん のみ/飲み のま/飲ま のめ/飲め",
    "tatsu": "たつ/立つ たっ/立っ たち/立ち たた/立た たて/立て",
    "hanasu": "はなす/話す はなし/話し はなさ/話さ はなせ/話せ",
    "tsukuru": "つくる/作る つくっ/作っ つくり/作り つくら/作ら つくれ/作れ つくろ/作ろ",
    "kiru2": "きる/着る きた/着た きて/着て きな/着な きま/着ま",
    "neru": "ねる/練る ねっ/練っ ねり/練り ねら/練ら",
    "tsugu": "つぐ/継ぐ つい/継い つぎ/継ぎ つが/継が",
    "tou": "とう/問う とい/問い とわ/問わ とえ/問え",
    "sou": "そう/沿う そっ/沿っ そい/沿い そわ/沿わ",
    "ou": "おう/負う おっ/負っ おい/負い おわ/負わ",
    "au": "あう/合う あっ/合っ あい/合い あわ/合わ あえ/合え",
    "kumu": "くむ/組む くん/組ん くみ/組み くま/組ま くめ/組め",
    "furu": "ふる/振る ふっ/振っ ふり/振り ふら/振ら",
    "haru": "はる/張る はっ/張っ はり/張り はら/張ら",
    "kasu": "かす/貸す かし/貸し かさ/貸さ かせ/貸せ",
    "utsu": "うつ/打つ うっ/打っ うち/打ち うた/打た うて/打て",
    "tsumu": "つむ/積む つん/積ん つみ/積み つま/積ま つめ/積め",
    "fumu": "ふむ/踏む ふん/踏ん ふみ/踏み ふま/踏ま",
    "katsu": "かつ/勝つ かっ/勝っ かち/勝ち かた/勝た かて/勝て",
    "matsu": "まつ/待つ まっ/待っ まち/待ち また/待た まて/待て",
    "yobu": "よぶ/呼ぶ よん/呼ん よび/呼び よば/呼ば よべ/呼べ",
    "tsuku": "つく/着く つい/着い つき/着き つか/着か つけ/着け",
    "kiru3": "きれ/切れ",
    "okosu": "おこす/起こす おこし/起こし おこさ/起こさ おこせ/起こせ",
    "kiku3": "きく/聴く きい/聴い きき/聴き きか/聴か",
    "hiraku": "ひらく/開く ひらい/開い ひらき/開き ひらか/開か ひらけ/開け",
    "ukeru": "うける/受ける うけた/受けた うけて/受けて うけま/受けま うけな/受けな うけら/受けら",
    "kaeru": "かえる/変える かえた/変えた かえて/変えて かえま/変えま かえな/変えな",
    "dasu2": "だす/出す だし/出し ださ/出さ",
}


def parts_of(spec):
    if spec is None or spec == "":
        return None
    return ["" if p == "-" else p for p in spec.split(",")]


def expand_item(item, line_no, src):
    """-> list of (reading, spelling, particles or None, dir or None)"""
    f = item.split("/")
    if f[0].startswith("@"):
        name = f[0][1:]
        if name not in MACROS:
            raise SystemExit(f"{src}:{line_no}: unknown macro {name}")
        p = f[1] if len(f) > 1 else ""
        d = f[2] if len(f) > 2 else ""
        out = []
        for m in MACROS[name].split():
            mf = m.split("/")
            out.append((mf[0], mf[1] if len(mf) > 1 else mf[0], parts_of(p), d or None))
        return out
    reading = f[0]
    spelling = f[1] if len(f) > 1 and f[1] else reading
    p = f[2] if len(f) > 2 else ""
    d = f[3] if len(f) > 3 else ""
    return [(reading, spelling, parts_of(p), d or None)]


def main():
    entries = []  # ('#', text) or ('L', ar, as, br, bs, plist or None, dir, where)
    for path in sorted(glob.glob(os.path.join(HERE, "dsl", "*.txt"))):
        src = os.path.basename(path)
        with open(path, encoding="utf-8") as fh:
            for no, raw in enumerate(fh, 1):
                line = raw.rstrip("\r\n")
                if not line.strip():
                    continue
                if line.startswith("#"):
                    entries.append(("#", line))
                    continue
                if " : " not in line:
                    raise SystemExit(f"{src}:{no}: missing ' : ' -> {line}")
                head, body = line.split(" : ", 1)
                h = head.split()
                if h[0] not in ("A", "B") or len(h) < 3:
                    raise SystemExit(f"{src}:{no}: bad header -> {head}")
                kind, hr, hs = h[0], h[1], h[2]
                hp, hd = None, None
                for extra in h[3:]:
                    if extra.startswith("p="):
                        hp = parts_of(extra[2:])
                    elif extra.startswith("d="):
                        hd = extra[2:]
                    else:
                        raise SystemExit(f"{src}:{no}: bad header option {extra}")
                for item in body.split():
                    for (r, s, p, d) in expand_item(item, no, src):
                        if "@" in r or "/" in s or "," in r or "," in s:
                            raise SystemExit(f"{src}:{no}: bad item {item}")
                        plist = p if p is not None else hp
                        direction = d or hd
                        if direction is None:
                            direction = kind if r == s else "AB"
                        if kind == "A":
                            entries.append(("L", hr, hs, r, s, plist, direction, f"{src}:{no}"))
                        else:
                            entries.append(("L", r, s, hr, hs, plist, direction, f"{src}:{no}"))

    # ---- sanity checks beyond the checker ----
    problems = []
    seen = {}
    bypair = {}
    out = []
    for e in entries:
        if e[0] == "#":
            out.append(e)
            continue
        _, ar, a_s, br, bs, plist, direction, where = e
        if len(br) < 2:
            problems.append(f"{where}: Br too short: {ar} {a_s} {br} {bs}")
            continue
        key = (ar, br, tuple(plist) if plist is not None else None)
        if key in seen:
            if seen[key][0] != (a_s, bs):
                problems.append(f"{where}: CONFLICT {ar}+{br} {a_s}/{bs} vs {seen[key][0]} at {seen[key][1]}")
            continue
        seen[key] = ((a_s, bs), where)
        pset = set(plist) if plist is not None else set(DEFAULT)
        clash = False
        for (o_as, o_bs, o_pset, o_where) in bypair.get((ar, br), []):
            if (o_as, o_bs) != (a_s, bs) and (o_pset & pset):
                problems.append(f"{where}: OVERLAP {ar}+{br} {a_s}/{bs} vs {o_as}/{o_bs} at {o_where} particles {sorted(o_pset & pset)}")
                clash = True
        if clash:
            continue
        bypair.setdefault((ar, br), []).append((a_s, bs, pset, where))
        out.append(e)

    # prefix overlaps: same Ar, Br1 is a proper prefix of Br2, overlapping particles, inconsistent spellings
    by_ar = {}
    for e in out:
        if e[0] == "L":
            by_ar.setdefault(e[1], []).append(e)
    for ar, lst in by_ar.items():
        for x in lst:
            for y in lst:
                if x is y:
                    continue
                if y[3].startswith(x[3]) and y[3] != x[3]:
                    px = set(x[5]) if x[5] is not None else set(DEFAULT)
                    py = set(y[5]) if y[5] is not None else set(DEFAULT)
                    if not (px & py):
                        continue
                    if x[2] != y[2] or not y[4].startswith(x[4]):
                        problems.append(f"PREFIX {ar}: {x[2]}+{x[3]}/{x[4]} ({x[7]}) vs {y[2]}+{y[3]}/{y[4]} ({y[7]})")

    # ---- write ----
    for old in glob.glob(os.path.join(OUT_DIR, "colloc_v121_nouns_*.tsv")):
        os.remove(old)
    files, cur, count = [], [], 0

    def flush():
        nonlocal cur, count
        if cur:
            files.append(cur)
        cur, count = [], 0

    # group = "# =====" comment line + following data lines
    groups, g = [], []
    for e in out:
        if e[0] == "#" and e[1].startswith("# ====="):
            if g:
                groups.append(g)
            g = [e]
        else:
            g.append(e)
    if g:
        groups.append(g)
    for g in groups:
        n = sum(1 for e in g if e[0] == "L")
        if count and count + n > MAX_LINES:
            flush()
        for e in g:
            if e[0] == "#":
                cur.append(e[1])
            else:
                _, ar, a_s, br, bs, plist, direction, _w = e
                cols = [ar, a_s, br, bs]
                ptxt = "/".join(p if p else "-" for p in plist) if plist is not None else ""
                if ptxt or direction != "AB":
                    cols.append(ptxt)
                if direction != "AB":
                    cols.append(direction)
                cur.append("\t".join(cols))
        count += n
    flush()
    total = 0
    header = ("# Addy IME v1.2.1 collocations: Sino-Japanese homophones (同音異義の漢語) and their partner words.\n"
              "# Ar<TAB>As<TAB>Br<TAB>Bs[<TAB>particles[<TAB>dir]]\n")
    for i, lines in enumerate(files, 1):
        p = os.path.join(OUT_DIR, f"colloc_v121_nouns_{i}.tsv")
        with open(p, "w", encoding="utf-8", newline="\n") as fh:
            fh.write(header)
            fh.write("\n".join(lines) + "\n")
        n = sum(1 for l in lines if not l.startswith("#"))
        total += n
        print(f"{os.path.basename(p)}: {n} lines")
    print(f"total {total} lines in {len(files)} files")
    with open(os.path.join(HERE, "problems.txt"), "w", encoding="utf-8") as fh:
        fh.write("\n".join(problems) + "\n")
    print(f"{len(problems)} problems -> problems.txt")


if __name__ == "__main__":
    main()
