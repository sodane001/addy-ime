"""Addy IME v1.2.0-pre.13: extend addy_lm.bin ("ADLM" v1) with conjugation-expanded verbs/adjectives
and manual unigram/bigram additions. Existing entries are NEVER overwritten.

usage: python -I build_v120pre13_lm.py <in addy_lm.bin> <out addy_lm.bin> <lm_verbs.tsv> <lm_extra.tsv>
"""
import struct
import sys

HDR = struct.Struct("<4sIIIII")
UNI = struct.Struct("<IHIHhBB")
BI = struct.Struct("<IHIHhH")

VERB_BIAS, VERB_POS = -255, 6


def read_lm(path):
    b = open(path, "rb").read()
    magic, ver, nu, nb, doff, _ = HDR.unpack_from(b, 0)
    assert magic == b"ADLM" and ver == 1
    data = b[doff:]
    s = lambda o, n: data[o:o + n * 2].decode("utf-16-le")
    uni, bi, p = {}, {}, HDR.size
    for _ in range(nu):
        ko, kl, so, sl, cb, pc, _r = UNI.unpack_from(b, p); p += UNI.size
        k = s(ko, kl); assert k not in uni; uni[k] = (s(so, sl), cb, pc)
    for _ in range(nb):
        ko, kl, so, sl, cb, _r = BI.unpack_from(b, p); p += BI.size
        k = s(ko, kl); assert k not in bi; bi[k] = (s(so, sl), cb)
    return uni, bi


def write_lm(path, uni, bi):
    for k in list(uni) + list(bi):
        assert all(ord(c) < 0x10000 for c in k), k  # Python order == UTF-16 code-unit order
    pool, cache = bytearray(), {}

    def put(t):
        if t not in cache:
            cache[t] = len(pool)
            pool.extend(t.encode("utf-16-le"))
        return cache[t]

    ur, br = bytearray(), bytearray()
    for k in sorted(uni):
        sf, cb, pc = uni[k]
        ur += UNI.pack(put(k), len(k), put(sf), len(sf), cb, pc, 0)
    for k in sorted(bi):
        sf, cb = bi[k]
        br += BI.pack(put(k), len(k), put(sf), len(sf), cb, 0)
    doff = HDR.size + len(ur) + len(br)
    blob = HDR.pack(b"ADLM", 1, len(uni), len(bi), doff, 0) + ur + br + pool
    open(path, "wb").write(blob)
    return len(blob)


# godan row tables: ending -> (a, i, e, o, te, ta)
GODAN = {
    "う": ("わ", "い", "え", "お", "って", "った"),
    "く": ("か", "き", "け", "こ", "いて", "いた"),
    "ぐ": ("が", "ぎ", "げ", "ご", "いで", "いだ"),
    "す": ("さ", "し", "せ", "そ", "して", "した"),
    "つ": ("た", "ち", "て", "と", "って", "った"),
    "ぶ": ("ば", "び", "べ", "ぼ", "んで", "んだ"),
    "む": ("ま", "み", "め", "も", "んで", "んだ"),
    "る": ("ら", "り", "れ", "ろ", "って", "った"),
}


def conj(reading, surface, typ):
    """yield (reading_form, surface_form)"""
    if typ == "g":
        end = reading[-1]
        a, i, e, o, te, ta = GODAN[end]
        if reading.endswith("いく") and surface.endswith("く"):  # 行く: いって / いった
            te, ta = "って", "った"
        rs, ss = reading[:-1], surface[:-1]
        sfx = [end, a + "ない", a + "なかった", a + "ないで", a + "なくて", a + "ず", a + "ずに",
               i + "ます", i + "ました", i + "ません", i + "ませんでした", i + "たい", i + "たかった", i + "ながら",
               i + "ましょう", i + "ましょうか",
               te, ta, te + "いる", te + "いた", te + "います", te + "いました", te + "ください", te + "しまった",
               te + "も", ta + "ら", o + "う", e + "ば", e + "る", e + "ない", e + "なかった",
               end + "よ", end + "ね", ta + "よ", ta + "ね", te + "ね", i + "ますね", i + "ましたね"]
    elif typ == "i":
        rs, ss = reading[:-1], surface[:-1]
        sfx = ["る", "ない", "なかった", "ないで", "なくて", "ず", "ずに", "ます", "ました", "ません", "ませんでした",
               "たい", "たかった", "ながら", "て", "た", "ている", "ていた", "ています", "ていました", "てください",
               "てしまった", "ても", "たら", "よう", "れば", "られる", "られない", "られなかった", "ましょう", "ましょうか",
               "るよ", "るね", "たよ", "たね", "てね", "ますね", "ましたね"]
    elif typ == "s":
        rs, ss = reading[:-2], surface[:-2]
        sfx = ["する", "しない", "しなかった", "します", "しました", "しません", "したい", "して", "した",
               "している", "していた", "しています", "してください", "しよう", "すれば", "したら", "しながら",
               "せずに", "できる", "できない", "できなかった", "しそう", "しそうです", "しておく", "しておきます",
               "しましょう", "しましょうか"]
    elif typ == "a":
        rs, ss = reading[:-1], surface[:-1]
        sfx = ["い", "かった", "くない", "くなかった", "くて", "ければ", "かったら", "そう", "すぎる", "すぎた",
               "くなる", "くなった", "いです", "かったです", "いよ", "いね", "かったね", "かったよ"]
    else:
        raise ValueError(typ)
    for x in sfx:
        yield rs + x, ss + x


# Readings that must stay function words / subsidiary verbs (written in Hiragana after a te-form).
# A generated conjugation never claims these (lesson from the 1000-sentence simulation: 降ります/置いた/見る).
PROTECTED = {
    "おります", "おりました", "おりません", "おいて", "おいた", "おく", "おきます", "おきました", "おこう",
    "いる", "いた", "いて", "います", "いました", "いく", "いった", "いって", "いきます", "くる", "きた", "きて",
    "きます", "みる", "みた", "みて", "みます", "ある", "あった", "あって", "あります", "しまう", "しまった",
    "しまって", "あげる", "あげた", "あげて", "くれる", "くれた", "くれて", "もらう", "もらった", "もらって",
    "ついて", "ついた", "について", "なって", "なった", "なる", "する", "した", "して", "します", "しました",
}


def main():
    src, dst, verbs_tsv, extra_tsv = sys.argv[1:5]
    uni, bi = read_lm(src)
    u0, b0 = len(uni), len(bi)
    added_u = added_b = skipped = replaced = removed = 0

    # Generate every conjugated form first; a reading produced by two different surfaces (帰る/変える,
    # 着く/付く) is homophonous and therefore left to context instead of being forced by a unigram.
    gen = {}
    for raw in open(verbs_tsv, encoding="utf-8"):
        raw = raw.rstrip("\r\n")
        if not raw or raw.startswith("#"):
            continue
        r, s, t = raw.split("\t")
        for kr, ks in conj(r, s, t):
            gen.setdefault(kr, set()).add(ks)
    ambiguous = 0
    for kr in sorted(gen):
        surfs = gen[kr]
        if len(surfs) > 1:
            ambiguous += 1
            continue
        if len(kr) < 3 or kr in uni or kr in PROTECTED:
            skipped += 1
            continue
        uni[kr] = (next(iter(surfs)), VERB_BIAS, VERB_POS)
        added_u += 1

    for raw in open(extra_tsv, encoding="utf-8"):
        raw = raw.rstrip("\r\n")
        if not raw or raw.startswith("#"):
            continue
        cols = raw.split("\t")
        if cols[0] == "U":
            _, r, s, cb, pc = cols
            if r in uni:
                skipped += 1
                continue
            uni[r] = (s, int(cb), int(pc)); added_u += 1
        elif cols[0] == "B":
            _, left, r, s, cb = cols
            k = left + "\t" + r
            if k in bi:
                skipped += 1
                continue
            bi[k] = (s, int(cb)); added_b += 1
        elif cols[0] == "R":  # replace (or add) an inherited unigram that the simulation proved wrong
            _, r, s, cb, pc = cols
            uni[r] = (s, int(cb), int(pc)); replaced += 1
        elif cols[0] == "X":  # remove an inherited unigram (homophone that must be left to context)
            if uni.pop(cols[1], None) is not None:
                removed += 1
        else:
            raise ValueError(raw)

    size = write_lm(dst, uni, bi)
    # round-trip verification
    u2, b2 = read_lm(dst)
    assert u2 == uni and b2 == bi
    print(f"unigram {u0} -> {len(uni)} (+{added_u}, replaced {replaced}, removed {removed}), "
          f"bigram {b0} -> {len(bi)} (+{added_b}), skipped(existing/short/protected) {skipped}, "
          f"ambiguous {ambiguous}, total {len(uni) + len(bi)}, bytes {size}")


if __name__ == "__main__":
    main()
