"""Reads addy_stat.bin (word costs) from Python: load() -> reading -> list of (spelling, lid, rid, cost, group), cheapest first."""
import os, struct
STAT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "addy_stat.bin"))
GROUPS = ["BOS", "OTHER", "FILLER", "ADVERB", "AUX", "PARTICLE", "VERB", "VERB_DEP", "VERB_SUFFIX", "NOUN", "NOUN_SUFFIX", "NUMBER",
          "NOUN_DEP", "ADJ", "ADJ_DEP", "ADJ_SUFFIX", "INTERJ", "CONJ", "PREFIX", "SYMBOL", "ADNOMINAL", "PROPER", "SAHEN", "NA_ADJ", "PRONOUN", "ADV_NOUN"]


def load(path=STAT):
    b = open(path, "rb").read()
    h = struct.unpack_from("<4s15I", b, 0)
    (magic, ver, pos_n, key_n, tok_n, conn_o, rc_o, rb_o, rc_n, pg_o, ki_o, tok_o, kp_o, sp_o, fs, resv) = h
    assert magic == b"ADST"
    groups = b[pg_o:pg_o + pos_n]
    kpb = b[kp_o:sp_o]
    spb = b[sp_o:]
    toks = list(struct.iter_unpack("<HHhHI", b[tok_o:tok_o + tok_n * 12]))
    out = {}
    for ko, kl, tc, ts in struct.iter_unpack("<IHHI", b[ki_o:ki_o + key_n * 12]):
        r = kpb[2 * ko:2 * (ko + kl)].decode("utf-16-le", "replace")
        l = []
        for lid, rid, cost, sl, so in toks[ts:ts + tc]:
            l.append((spb[2 * so:2 * (so + sl)].decode("utf-16-le", "replace"), lid, rid, cost, groups[lid]))
        l.sort(key=lambda x: x[3])
        out[r] = l
    return out


if __name__ == "__main__":
    import sys
    d = load()
    print(len(d), "readings")
    for r in sys.argv[1:]:
        print(r, [(s, GROUPS[g], c) for s, lid, rid, c, g in d.get(r, [])][:30])
