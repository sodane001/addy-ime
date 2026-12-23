"""Addy IME v1.2.6: offline look at the three-way arbitration (MS-IME on).
usage: python -I -X utf8 tri_sweep.py <input.tsv>,<out.tsv>,<holdout cats or ->  [more triples ...] [--list N]
The simulator must have been run with ADDY_TUNE=triLog=1 (records 'T:reading|M|A|S|mM|mA|why|used|ctx;' in column 8).
For every record where M != A, flipping the decision (M -> A or A -> M) is tried on the committed text alone and the
sentence re-scored. Prints FIX / BREAK counts by (why, current decision, margin bucket). Estimate only.
"""
import sys, os, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from score import norm

lst = int(sys.argv[sys.argv.index("--list") + 1]) if "--list" in sys.argv else 0
triples = [a for a in sys.argv[1:] if "," in a]
stat = collections.defaultdict(lambda: [0, 0, 0])  # fix, break, neutral
ex = collections.defaultdict(list)


def bucket(m):
    if m < 0:
        return "unr"
    for t in (100, 200, 300, 500, 800, 1200, 2000, 3000, 5000):
        if m < t:
            return f"<{t}"
    return ">=5000"


for tr in triples:
    src, out, hold = tr.split(",", 2)
    hold = set(hold.split(",")) if hold != "-" else set()
    cats = [l.rstrip("\n").split("\t")[3] for l in open(src, encoding="utf-8") if l.strip()]
    rows = [l.rstrip("\n").split("\t") for l in open(out, encoding="utf-8") if l.strip()]
    for cat, r in zip(cats, rows):
        if cat in hold:
            continue
        r = r + [""] * 9
        alts = [norm(e) for e in r[2].split(" || ")]
        got = r[3]
        ok = norm(got) in alts
        for item in r[7].split(";"):
            if not item.startswith("T:"):
                continue
            f = item[2:].split("|")
            if len(f) < 9:
                continue
            rd, M, A, S, mM, mA, why, used, ctx = f[:9]
            if M == A:
                continue
            mM, mA = int(mM), int(mA)
            cur, alt = (A, M) if used == "A" else (M, A)
            if cur not in got:
                continue
            ok2 = norm(got.replace(cur, alt, 1)) in alts
            eff = 0 if (ok2 and not ok) else (1 if (ok and not ok2) else 2)
            diff = "unr" if (mM < 0 or mA < 0) else bucket(mM - mA)
            key = (why, used, ctx, bucket(mM), diff)
            stat[key][eff] += 1
            if eff < 2 and len(ex[key]) < 6:
                ex[key].append(f"{'FIX' if eff == 0 else 'BRK'} {rd}: M={M} A={A} S={S} | {r[2].split(' || ')[0]}")

print("why used ctx  mM-bucket  (mM-mA)-bucket   fix  break  neutral")
for k in sorted(stat, key=lambda k: (k[0], k[1], k[2], k[3], k[4])):
    f, b, n = stat[k]
    if f + b == 0:
        continue
    print(f"{k[0]} {k[1]} {k[2]}  {k[3]:>7} {k[4]:>7}   {f:4d} {b:4d} {n:4d}")
    if lst:
        for e in ex[k][:lst]:
            print("      " + e)
