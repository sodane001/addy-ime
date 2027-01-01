"""Offline sweep of the arbitration threshold between a base engine and the statistical model (v1.2.1).

    python -I -X utf8 arb_sweep.py <input.tsv> <sim_out_with_arb_log.tsv> <holdout cats> [report.txt] [--filters] [--kinds]

The simulator must have been run with flag bit 8 (log disagreements) and the override margin = never, e.g.
    MS-IME base : sim_cur.exe <dict> input.tsv out.tsv 1 0 0 1073741824 8
    Addy base   : sim_cur.exe <dict> input.tsv out.tsv 0 0 0 - 1032 1073741824      (1032 = 8 + 1024)
Column 8 of its output lists every region where the base engine and the model disagree:
    reading|base rendering|model rendering|margin|M|kind;
    margin -1 = the model cannot produce the base text, -2 = no base text
    kind   X = different word boundaries, H = same boundaries / another part of speech, P = same boundaries and
           parts of speech (a bare homophone swap: the margin is only the word-frequency prior)
For each threshold T the committed text is re-derived by replacing the base rendering with the model's in every
region whose margin >= T, and re-scored. This ignores how PolishTopCandidate treats the new hint, so it is an
estimate used only to choose T; the real number comes from re-running the simulator with that T.

--filters also sweeps the engine's weak-spot filters (DictionaryEngine::ArbitrateMsWithStat):
    the model wrote fewer kanji (会った -> あった) / a bare kanji noun for an inflected word (買いたい -> 解体) /
    introduced Arabic digits (四月 -> 4月)
--kinds   also sweeps an extra margin required for kind P (and H) regions.
--unreach regions the model cannot produce at all (margin -1) are replaced too.
"""
import collections
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from score import norm  # noqa: E402

NEVER = 10 ** 9


def n_kanji(t):
    return sum(1 for c in t if "一" <= c <= "鿿" or c == "々")


def is_hira(c):
    return "ぁ" <= c <= "ゖ"


def has_digit(t):
    return any(c.isdigit() for c in t)


def blocked(ms, st):
    """The same three tests as the engine."""
    km, ks = n_kanji(ms), n_kanji(st)
    if ks < km:
        return "k"
    if ks > 0 and km > 0 and not any(is_hira(c) for c in st) and ms and is_hira(ms[-1]):
        return "i"
    if has_digit(st) and not has_digit(ms):
        return "d"
    return ""


def show(x):
    return "never" if x >= NEVER else str(x)


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    with_filters = "--filters" in sys.argv
    with_kinds = "--kinds" in sys.argv
    unreach = "--unreach" in sys.argv
    src, simout, hold = args[:3]
    rep = args[3] if len(args) > 3 else None
    holdout = set(hold.split(","))
    cats = [l.rstrip("\n").split("\t")[3] for l in open(src, encoding="utf-8") if l.strip()]
    rows = [l.rstrip("\n").split("\t") for l in open(simout, encoding="utf-8") if l.strip()]
    assert len(cats) == len(rows)
    thresholds = [0, 300, 600, 800, 1000, 1250, 1500, 2000, 2500, 3000, 4000, NEVER]
    # (filters on?, bypass margin, extra margin for kind P, extra margin for kind H)
    configs = [(False, NEVER, 0, 0)]
    if with_filters:
        configs += [(True, NEVER, 0, 0), (True, 3000, 0, 0), (True, 2000, 0, 0)]
    if with_kinds:
        configs += [(False, NEVER, 500, 0), (False, NEVER, 1000, 0), (False, NEVER, 2000, 0), (False, NEVER, NEVER, 0),
                    (False, NEVER, 1000, 1000), (False, NEVER, NEVER, 1000), (False, NEVER, NEVER, NEVER)]
        if with_filters:
            configs += [(True, NEVER, 1000, 0), (True, NEVER, NEVER, 0), (True, 2000, NEVER, 0)]
    stat = {(t, c): collections.Counter() for t in thresholds for c in configs}
    detail = collections.Counter()
    detail_exp = {}
    n_dev = n_hold = 0
    for cat, r in zip(cats, rows):
        r = r + [""] * 8
        exp, got, arb = r[2], r[3], r[7]
        alts = [norm(e) for e in exp.split(" || ")]
        is_hold = cat in holdout
        if is_hold:
            n_hold += 1
        else:
            n_dev += 1
        key = "hold" if is_hold else "dev"
        recs = []
        for item in arb.split(";"):
            f = item.split("|")
            if len(f) >= 5:
                recs.append((f[0], f[1], f[2], int(f[3]), blocked(f[1], f[2]), f[5] if len(f) >= 6 else "X"))
        base_ok = norm(got) in alts
        for t in thresholds:
            for cfg in configs:
                filt, bypass, p_extra, h_extra = cfg
                text = got
                for _, ms, st, m, b, kd in recs:
                    if ms not in text:
                        continue
                    if m == -1 and unreach:
                        text = text.replace(ms, st, 1)
                        continue
                    need = t + (p_extra if kd == "P" else (h_extra if kd == "H" else 0))
                    if m < need or m < 0:
                        continue
                    if filt and b and m < bypass:
                        continue
                    text = text.replace(ms, st, 1)
                stat[(t, cfg)][key] += norm(text) in alts
        if not is_hold:
            for rd, ms, st, m, b, kd in recs:
                if ms not in got:
                    continue
                alt_ok = norm(got.replace(ms, st, 1)) in alts
                eff = "FIX" if (alt_ok and not base_ok) else ("BREAK" if (base_ok and not alt_ok) else None)
                if eff:
                    k = (m, eff, rd, ms, st, kd + b)
                    detail[k] += 1
                    detail_exp.setdefault(k, exp)
    lines = [f"DEV n={n_dev} HOLDOUT n={n_hold}"]
    for cfg in configs:
        filt, bypass, p_extra, h_extra = cfg
        name = "no filters" if not filt else ("filters" + ("" if bypass >= NEVER else f", bypass at {bypass}"))
        if p_extra or h_extra:
            name += f"; P +{show(p_extra)}, H +{show(h_extra)}"
        lines.append(f"--- {name} ---   threshold / DEV / HOLDOUT")
        for t in thresholds:
            c = stat[(t, cfg)]
            lines.append(f"{show(t)}\t{c['dev']} ({100 * c['dev'] / max(n_dev, 1):.2f}%)\t"
                         f"{c['hold']} ({100 * c['hold'] / max(n_hold, 1):.2f}%)")
    lines.append("")
    lines.append("DEV regions by kind and margin bucket (sentences / distinct types): fixes, breaks")
    b_s = collections.defaultdict(lambda: [0, 0, 0, 0])
    for (m, eff, rd, ms, st, b), cnt in detail.items():
        bk = (b[0], m if m < 0 else (m // 500) * 500)
        i = 0 if eff == "FIX" else 2
        b_s[bk][i] += cnt
        b_s[bk][i + 1] += 1
    for bk in sorted(b_s):
        f, ft, br, brt = b_s[bk]
        lines.append(f"  {bk[0]} {bk[1]}\tfix {f} / {ft}\tbreak {br} / {brt}")
    print("\n".join(lines))
    if rep:
        with open(rep, "w", encoding="utf-8") as f:
            f.write("\n".join(lines) + "\n\n")
            for (m, eff, rd, ms, st, b), cnt in sorted(detail.items(), key=lambda d: (-d[0][0], d[0][1])):
                f.write(f"{m}\t{eff}\tx{cnt}\t{b}\t{rd}\tBASE={ms}\tSTAT={st}\t期待={detail_exp[(m, eff, rd, ms, st, b)]}\n")


if __name__ == "__main__":
    main()
