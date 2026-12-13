"""Build addy_stat.bin: the statistical conversion model of Addy IME v1.2.1.

    python -I -X utf8 build_v121_stat.py <mozc_dict_dir> <mozc_oss_dir> <out addy_stat.bin> [options] [extra.tsv ...]

The shipped model is built with the two extra files of this folder, in this order:
    python -I -X utf8 build_v121_stat.py <mozc_dict_dir> <mozc_oss_dir> <out addy_stat.bin> stat_prior_v121.tsv stat_fold_v121.tsv
(stat_fold_v121.tsv is generated against the model built with stat_prior_v121.tsv alone; see tools/sim/lm_fold_filter.py.)

Inputs (Mozc OSS data, BSD 3-Clause; the dictionary is derived from IPAdic, see TERMS):
    <mozc_dict_dir>/dictionary00.txt .. dictionary09.txt   reading \t lid \t rid \t cost \t surface
    <mozc_oss_dir>/connection_single_column.txt             N, then N*N costs (index = rid * N + lid)
    <mozc_oss_dir>/id.def                                   "<id> <POS feature>"
    <mozc_oss_dir>/segmenter.def                            bunsetsu boundary rules "<left> <right> <true|false>"

Build-time adjustments of the Mozc data (all on by default, see the options):
    * Kanji numerals: a surface with ASCII digits whose reading has no digit becomes kanji numerals
      (ひとつ -> 一つ, じゅうにがつ -> 十二月). Latin-letter names (CO2, F1) and proper nouns are left alone.
    * Proper-noun prior: --penalty-person/-place/-org/-proper add a cost to names so that they do not beat
      ordinary words. Nothing is removed, so every name stays reachable. Default: place names +300 only.
    * Kana tie-break: a content word whose hiragana token beats the kanji token of the same key/lid/rid by less
      than --kana-penalty loses to it (いか -> 行か, わたっ -> 渡っ, おじ -> 叔父).
    * Sentence-edge penalties: Mozc's boundary.def is compiled into a prefix / suffix penalty per POS id.

extra.tsv rows (UTF-8, "#" = comment), applied in file order after the adjustments above:
    reading \t surface \t cost [\t lid [\t rid]]   add a token (replaces the same reading/surface/lid/rid)
    - \t reading \t surface                        remove every token of that reading with that surface
    * \t reading \t surface \t delta [\t lid [\t rid]]   add delta to the cost of those tokens (negative = prefer)
    PREFIX|SUFFIX \t feature_regexp \t penalty     sentence-edge rule in boundary.def syntax, tried before that file
  A last column that starts with "#" is a comment.

Output "ADST" v1 (little endian, everything memory-mapped by MappedStatDict in StatEngine.h):
    header (64 B)
    connection matrix   int16[N * N]            cost(rid, lid)
    boundary rows       u16 rowClass[N] + rowClassCount bitsets of N bits (bit lid of row rid = clause boundary)
    pos group           u8[N]                   coarse POS class of every id (see POS_GROUPS)
    edge penalties      u16 prefixPenalty[N] + u16 suffixPenalty[N]   (optional; header field 15 = its offset, 0 = absent)
                        from <mozc_oss_dir>/boundary.def: cost added to a word that starts / ends the whole input
    key index           (u32 keyOff, u16 keyLen, u16 tokenCount, u32 tokenStart)[keyCount]   sorted by UTF-16 units
    tokens              (u16 lid, u16 rid, i16 cost, u16 surfLen, u32 surfOff)[tokenCount]    cost ascending per key
    key pool / surface pool   UTF-16LE
"""
import argparse
import glob
import os
import re
import struct
import sys
import time

POS_GROUPS = [
    "BOS/EOS", "その他", "フィラー", "副詞", "助動詞", "助詞", "動詞,自立", "動詞,非自立", "動詞,接尾",
    "名詞", "名詞,接尾", "名詞,数", "名詞,非自立", "形容詞,自立", "形容詞,非自立", "形容詞,接尾",
    "感動詞", "接続詞", "接頭詞", "記号", "連体詞", "名詞,固有名詞", "名詞,サ変接続", "名詞,形容動詞語幹",
    "名詞,代名詞", "名詞,副詞可能",
]

# All defaults below were tuned on the DEV side of the 30,000-sentence simulation (statistical engine alone).
# Proper nouns: 人名 0 (boundary.def already demotes a name at the start of the input, which fixes あさかみを ->
# 浅上を; 400+ starts to lose 渡辺/清水/木村 to katakana or kana), 地域 300 (富山 no longer eats 母と山), others 0.
DEFAULT_PENALTY = {"person": 0, "place": 300, "org": 0, "proper": 0}
DEFAULT_KANA_PENALTY = 150   # 200 already turns なくなった into 亡くなった
DEFAULT_KANA_POS = "動詞,自立|名詞,一般|名詞,サ変接続|名詞,形容動詞語幹"   # adjectives: おとなしい must not become 大人しい
HAS_KANJI = re.compile("[一-鿿々]")

KANJI_DIGITS = "〇一二三四五六七八九"
DIGIT_RUN = re.compile(r"[0-9]+")
HAS_DIGIT = re.compile(r"[0-9０-９]")
HAS_LATIN = re.compile(r"[A-Za-zＡ-Ｚａ-ｚ]")
FULLWIDTH_DIGITS = str.maketrans("０１２３４５６７８９", "0123456789")


def kanji_number(s):
    """'5' -> 五, '12' -> 十二, '20' -> 二十 (only 1-2 digit numbers reach this)."""
    n = int(s)
    tens, ones = divmod(n, 10)
    out = ("" if tens <= 1 else KANJI_DIGITS[tens]) + ("十" if tens else "")
    return out + (KANJI_DIGITS[ones] if ones else "")


# Digits that are part of a name or a unit stay as they are: 110番, 731部隊, 74式戦車, 3ラン, 8ミリ, ナンバー2,
# ポケモン3, 2ちゃんねる (the reading is English, a serial number or a title, not a Japanese number word).
KEEP_DIGITS = re.compile(r"[0-9]{3}|0[0-9]|[0-9]{2}式|[0-9][ァ-ヶー]|[ァ-ヶー][0-9]+$|[0-9]ちゃん")


def numeral_surface(reading, surf):
    """Surface with ASCII digits -> kanji numerals, or None to leave the token alone."""
    s = surf.translate(FULLWIDTH_DIGITS).replace("100均", "百均")
    if not HAS_DIGIT.search(s):
        return s
    # a lone zero is ゼロ / 零 by its reading (カロリー0 -> カロリーゼロ, 0から始める -> ゼロから始める)
    if "0" in s and not re.search(r"[1-9]0|0[0-9]", s):
        if "ぜろ" in reading:
            s = s.replace("0", "ゼロ")
        elif reading == "れい":
            s = s.replace("0", "零")
        else:
            return None
        return s if not HAS_DIGIT.search(s) else None
    if KEEP_DIGITS.search(s):
        return None
    return DIGIT_RUN.sub(lambda m: kanji_number(m.group(0)), s)


def pos_group(feature):
    f = feature.split(",")
    two = f[0] + "," + f[1]
    if two in POS_GROUPS:
        return POS_GROUPS.index(two)
    return POS_GROUPS.index(f[0])


def load_ids(path):
    ids = []
    for line in open(path, encoding="utf-8"):
        line = line.rstrip("\n")
        if not line:
            continue
        i, feat = line.split(" ", 1)
        assert int(i) == len(ids)
        ids.append(feat)
    return ids


def load_connection(path, n):
    with open(path, encoding="ascii") as f:
        size = int(f.readline())
        assert size == n, (size, n)
        vals = [int(x) for x in f]
    assert len(vals) == n * n, len(vals)
    vals[0] = 0
    assert min(vals) >= 0 and max(vals) < 32768
    return vals


def compile_boundary(path, ids):
    """Same semantics as Mozc gen_segmenter_code.py: first matching rule wins, patterns are anchored regexes."""
    n = len(ids)
    full = (1 << n) - 1

    def mask(pattern):
        if pattern == "*":
            return full
        rx = re.compile("^" + pattern.replace("*", "[^,]+"))
        m = 0
        for i, feat in enumerate(ids):
            if rx.match(feat):
                m |= 1 << i
        return m

    decided = [0] * n
    value = [0] * n
    rules = 0
    for line in open(path, encoding="utf-8"):
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        cols = line.split()
        assert len(cols) == 3 and cols[2] in ("true", "false"), line
        lm, rm = mask(cols[0]), mask(cols[1])
        rules += 1
        for rid in range(n):
            if not (lm >> rid) & 1:
                continue
            new = rm & ~decided[rid]
            if not new:
                continue
            decided[rid] |= new
            if cols[2] == "true":
                value[rid] |= new
    assert all(d == full for d in decided), "segmenter.def has no default rule"
    return value, rules


def compile_edge_penalties(path, ids, own_rules=()):
    """boundary.def -> (prefixPenalty[id], suffixPenalty[id]); semantics as documented in the file itself:
    patterns are anchored at the start of the feature, '*' is one field, a pattern without a trailing comma must
    end at a field boundary, the first matching rule in file order wins, no match = 0.
    own_rules (PREFIX/SUFFIX rows of the extra.tsv files) are tried before the rules of boundary.def."""
    n = len(ids)
    table = {"PREFIX": [None] * n, "SUFFIX": [None] * n}
    rules = 0
    lines = [" ".join(r) for r in own_rules] + list(open(path, encoding="utf-8"))
    for line in lines:
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        cols = line.split()
        assert len(cols) == 3 and cols[0] in table, line
        src = "^" + cols[1].replace("*", "[^,]+")
        if not cols[1].endswith(","):
            src += "(?:,|$)"
        rx = re.compile(src)
        pen = max(0, min(65535, int(cols[2])))
        t = table[cols[0]]
        rules += 1
        for i, feat in enumerate(ids):
            if t[i] is None and rx.match(feat):
                t[i] = pen
    return [p or 0 for p in table["PREFIX"]], [p or 0 for p in table["SUFFIX"]], rules


def u16key(s):
    return s.encode("utf-16-be")


def clamp16(v):
    return max(-32768, min(32767, v))


def main():
    t0 = time.time()
    ap = argparse.ArgumentParser(description="Build addy_stat.bin (Addy IME v1.2.1 statistical model)")
    ap.add_argument("mozc_dict_dir")
    ap.add_argument("mozc_oss_dir")
    ap.add_argument("out")
    ap.add_argument("extras", nargs="*", help="extra.tsv files (see module docstring)")
    ap.add_argument("--keep-digits", action="store_true", help="do not turn ASCII digits into kanji numerals")
    ap.add_argument("--penalty-person", type=int, default=DEFAULT_PENALTY["person"], help="cost added to 固有名詞,人名")
    ap.add_argument("--penalty-place", type=int, default=DEFAULT_PENALTY["place"], help="cost added to 固有名詞,地域")
    ap.add_argument("--penalty-org", type=int, default=DEFAULT_PENALTY["org"], help="cost added to 固有名詞,組織")
    ap.add_argument("--penalty-proper", type=int, default=DEFAULT_PENALTY["proper"], help="cost added to 固有名詞,一般")
    ap.add_argument("--kana-penalty", type=int, default=DEFAULT_KANA_PENALTY,
                    help="content words: cost added to the hiragana token when a kanji token of the same key/lid/rid "
                         "costs less than this much more (0 = off)")
    ap.add_argument("--kana-penalty-all", action="store_true",
                    help="apply --kana-penalty to every such hiragana token, however far the kanji token is")
    ap.add_argument("--kana-penalty-pos", default=DEFAULT_KANA_POS, help="'|'-separated POS feature prefixes")
    ap.add_argument("--no-edge-penalty", action="store_true",
                    help="do not emit the boundary.def prefix/suffix penalty section")
    ap.add_argument("--log", default="", help="write the list of numeral rewrites / extra-row effects here")
    args = ap.parse_args()
    dict_dir, oss_dir, out_path = args.mozc_dict_dir, args.mozc_oss_dir, args.out
    log = open(args.log, "w", encoding="utf-8") if args.log else None

    ids = load_ids(os.path.join(oss_dir, "id.def"))
    n = len(ids)
    # StatEngine.h hard-codes these ids (MappedStatDict::kId*); fail the build if id.def ever changes.
    assert ids[1851] == "名詞,一般,*,*,*,*,*" and ids[2044] == "名詞,数,アラビア数字,*,*,*,*", "id.def changed"
    assert ids[2643].startswith("記号,アルファベット") and ids[2644].startswith("記号,一般"), "id.def changed"
    assert ids[2645] == "記号,句点,*,*,*,*,!" and ids[2648] == "記号,句点,*,*,*,*,?", "id.def changed"
    conn = load_connection(os.path.join(oss_dir, "connection_single_column.txt"), n)
    bvalue, nrules = compile_boundary(os.path.join(oss_dir, "segmenter.def"), ids)
    print(f"ids={n} connection={len(conn)} segmenter rules={nrules}")

    # proper-noun classes by POS feature
    penalty = [0] * n
    proper = [False] * n
    for i, feat in enumerate(ids):
        if feat.startswith("名詞,固有名詞,人名"):
            penalty[i] = args.penalty_person
        elif feat.startswith("名詞,固有名詞,地域"):
            penalty[i] = args.penalty_place
        elif feat.startswith("名詞,固有名詞,組織"):
            penalty[i] = args.penalty_org
        elif feat.startswith("名詞,固有名詞"):
            penalty[i] = args.penalty_proper
        proper[i] = feat.startswith("名詞,固有名詞")

    entries = {}  # reading -> {(surface, lid, rid): cost}
    total = numerals = penalized = 0
    for p in sorted(glob.glob(os.path.join(dict_dir, "dictionary0*.txt"))):
        for line in open(p, encoding="utf-8"):
            c = line.rstrip("\r\n").split("\t")
            if len(c) < 5:
                continue
            r, lid, rid, cost, surf = c[0], int(c[1]), int(c[2]), int(c[3]), c[4]
            if not r or not surf or len(r) > 40 or len(surf) > 60 or lid >= n or rid >= n:
                continue
            total += 1
            if (not args.keep_digits and HAS_DIGIT.search(surf) and not HAS_DIGIT.search(r)
                    and not HAS_LATIN.search(surf) and not proper[lid]):
                new = numeral_surface(r, surf)
                if log:
                    log.write(f"numeral\t{r}\t{surf}\t{new}\t{cost}\t{lid}\t{rid}\n")
                if new:
                    surf = new
                    numerals += 1
            if penalty[lid]:
                cost += penalty[lid]
                penalized += 1
            d = entries.setdefault(r, {})
            k = (surf, lid, rid)
            if k not in d or cost < d[k]:
                d[k] = cost
    print(f"mozc rows={total} keys={len(entries)} numerals rewritten={numerals} proper nouns penalized={penalized}")

    # Content words: the model often prefers the hiragana token over the kanji token of the SAME key/lid/rid by a
    # hair (いか 304 / 行か 398, わたっ 2926 / 渡っ 3054). Words normally written in kana have a far cheaper kana
    # token (ある, いる, する), so only the near ties flip.
    if args.kana_penalty > 0:
        kana_pos = tuple(p for p in args.kana_penalty_pos.split("|") if p)
        content = [f.startswith(kana_pos) for f in ids]
        flipped = 0
        for r, d in entries.items():
            best_kanji = {}
            for (surf, lid, rid), cost in d.items():
                if content[lid] and surf != r and HAS_KANJI.search(surf):
                    k = (lid, rid)
                    if k not in best_kanji or cost < best_kanji[k]:
                        best_kanji[k] = cost
            for (lid, rid), kc in best_kanji.items():
                c = d.get((r, lid, rid))
                if c is None or c > kc:
                    continue
                if args.kana_penalty_all or kc < c + args.kana_penalty:
                    d[(r, lid, rid)] = c + args.kana_penalty
                    flipped += 1
                    if log:
                        log.write(f"kana\t{r}\t{c}\t{kc}\t{lid}\t{rid}\n")
        print(f"kana tokens penalized (+{args.kana_penalty}): {flipped}")

    added = removed = adjusted = 0
    edge_rules = []
    for p in args.extras:
        for ln, line in enumerate(open(p, encoding="utf-8-sig"), 1):    # tolerate a BOM from Windows editors
            line = line.rstrip("\r\n")
            if not line or line.startswith("#"):
                continue
            c = line.split("\t")
            while len(c) > 1 and c[-1].startswith("#"):     # trailing comment column
                c.pop()
            try:
                if c[0] in ("PREFIX", "SUFFIX"):
                    int(c[2])
                    edge_rules.append((c[0], c[1], c[2]))
                    continue
                if c[0] == "-":
                    d = entries.get(c[1], {})
                    hit = [k for k in d if k[0] == c[2]]
                    for k in hit:
                        del d[k]
                    removed += len(hit)
                    if log and not hit:
                        log.write(f"extra-miss\t{p}:{ln}\t{line}\n")
                    continue
                if c[0] == "*":
                    d = entries.get(c[1], {})
                    want_lid = int(c[4]) if len(c) > 4 and c[4] else None
                    want_rid = int(c[5]) if len(c) > 5 and c[5] else None
                    hit = [k for k in d if k[0] == c[2] and want_lid in (None, k[1]) and want_rid in (None, k[2])]
                    for k in hit:
                        d[k] += int(c[3])
                    adjusted += len(hit)
                    if log and not hit:
                        log.write(f"extra-miss\t{p}:{ln}\t{line}\n")
                    continue
                r, surf, cost = c[0], c[1], int(c[2])
                lid = int(c[3]) if len(c) > 3 and c[3] else 1851
                rid = int(c[4]) if len(c) > 4 and c[4] else lid
                assert r and surf and 0 <= lid < n and 0 <= rid < n and len(r) <= 40 and len(surf) <= 60
            except (IndexError, ValueError, AssertionError):
                raise SystemExit(f"bad extra row {p}:{ln}: {line!r}")
            entries.setdefault(r, {})[(surf, lid, rid)] = cost
            added += 1
    if args.extras:
        print(f"extra rows: +{added} -{removed} *{adjusted}")
    if log:
        log.close()

    keys = sorted((k for k in entries if entries[k]), key=u16key)
    key_pool = bytearray()
    surf_pool = bytearray()
    surf_off = {}
    key_index = bytearray()
    tokens = bytearray()
    tok_count = 0
    for k in keys:
        toks = sorted(((cost, surf, lid, rid) for (surf, lid, rid), cost in entries[k].items()),
                      key=lambda t: (t[0], u16key(t[1]), t[2], t[3]))
        kb = k.encode("utf-16-le")
        assert len(toks) < 65536
        key_index += struct.pack("<IHHI", len(key_pool) // 2, len(kb) // 2, len(toks), tok_count)
        key_pool += kb
        for cost, surf, lid, rid in toks:
            off = surf_off.get(surf)
            sb = surf.encode("utf-16-le")
            if off is None:
                off = len(surf_pool) // 2
                surf_off[surf] = off
                surf_pool += sb
            tokens += struct.pack("<HHhHI", lid, rid, clamp16(cost), len(sb) // 2, off)
            tok_count += 1

    # boundary rows compressed by identical rows
    row_bytes = (n + 7) // 8
    row_class = []
    rows = {}
    for rid in range(n):
        b = bvalue[rid].to_bytes(row_bytes, "little")
        row_class.append(rows.setdefault(b, len(rows)))
    row_blob = b"".join(sorted(rows, key=rows.get))

    groups = bytes(pos_group(f) for f in ids)
    conn_blob = struct.pack(f"<{n * n}h", *conn)

    def pad(b):
        return b + b"\0" * (-len(b) % 4)

    # sentence-edge penalties (Mozc ApplyPrefixSuffixPenalty); placed before the key index, the pools stay last
    edge_blob = b""
    if not args.no_edge_penalty:
        prefix_pen, suffix_pen, erules = compile_edge_penalties(os.path.join(oss_dir, "boundary.def"), ids, edge_rules)
        edge_blob = pad(struct.pack(f"<{n}H", *prefix_pen) + struct.pack(f"<{n}H", *suffix_pen))
        print(f"boundary.def rules={erules} prefix>0: {sum(1 for p in prefix_pen if p)} ids, "
              f"suffix>0: {sum(1 for p in suffix_pen if p)} ids")

        def spot(label, table, pattern):
            hit = sorted({table[i] for i, f in enumerate(ids) if re.match(pattern, f)})
            print(f"  {label} {pattern}: {hit}")
        spot("prefix", prefix_pen, "動詞,非自立,")
        spot("prefix", prefix_pen, "助詞,格助詞,")
        spot("prefix", prefix_pen, "助詞,格助詞,引用,[^,]+,[^,]+,[^,]+,と$")
        spot("prefix", prefix_pen, "形容詞,非自立,")
        spot("suffix", suffix_pen, "動詞,自立,[^,]+,[^,]+,[^,]+,連用タ接続")
        spot("suffix", suffix_pen, "動詞,自立,[^,]+,[^,]+,[^,]+,基本形")

    sections = [conn_blob, pad(struct.pack(f"<{n}H", *row_class)), pad(row_blob), pad(groups),
                bytes(key_index), bytes(tokens), pad(bytes(key_pool)), pad(bytes(surf_pool))]
    offs = []
    pos = 64
    edge_off = 0
    for i, s in enumerate(sections):
        if i == 4 and edge_blob:
            edge_off = pos
            pos += len(edge_blob)
        offs.append(pos)
        pos += len(s)
    if edge_blob:
        sections.insert(4, edge_blob)
    header = struct.pack("<4sIIIIIIIIIIIIIII", b"ADST", 1, n, len(keys), tok_count,
                         offs[0], offs[1], offs[2], len(rows), offs[3], offs[4], offs[5], offs[6], offs[7], pos,
                         edge_off)
    assert len(header) == 64
    with open(out_path, "wb") as f:
        f.write(header)
        for s in sections:
            f.write(s)
    print(f"keys={len(keys)} tokens={tok_count} surfaces={len(surf_off)} boundary row classes={len(rows)}")
    print(f"wrote {out_path} ({pos:,} B) in {time.time() - t0:.1f}s")

    # read-back verification
    data = open(out_path, "rb").read()
    assert len(data) == pos
    h = struct.unpack("<4sIIIIIIIIIIIIIII", data[:64])
    assert h[0] == b"ADST" and h[2] == n and h[3] == len(keys) and h[4] == tok_count and h[14] == pos
    step = max(1, len(keys) // 2000)
    for probe in list(range(0, len(keys), step)) + [len(keys) - 1]:
        ko, kl, tc, ts = struct.unpack_from("<IHHI", data, offs[4] + probe * 12)
        k = data[offs[6] + ko * 2: offs[6] + (ko + kl) * 2].decode("utf-16-le")
        assert k == keys[probe] and tc == len(entries[k])
        prev_cost = -99999
        for j in range(tc):
            lid, rid, cost, sl, so = struct.unpack_from("<HHhHI", data, offs[5] + (ts + j) * 12)
            s = data[offs[7] + so * 2: offs[7] + (so + sl) * 2].decode("utf-16-le")
            assert (s, lid, rid) in entries[k] and clamp16(entries[k][(s, lid, rid)]) == cost
            assert cost >= prev_cost
            prev_cost = cost
    assert struct.unpack_from("<h", data, offs[0] + (283 * n + 0) * 2)[0] == conn[283 * n]
    assert h[15] == edge_off
    if edge_off:
        assert 64 <= edge_off and edge_off + n * 4 <= offs[6]
        assert list(struct.unpack_from(f"<{n}H", data, edge_off)) == prefix_pen
        assert list(struct.unpack_from(f"<{n}H", data, edge_off + n * 2)) == suffix_pen
    print("read-back OK")


if __name__ == "__main__":
    main()
