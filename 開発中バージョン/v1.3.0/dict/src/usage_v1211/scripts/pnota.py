r"""pnota.py <folder> <pass prefixes> [min bad] : pairs of spellings (before -> after) of the notation passes, better/worse on tx and on dev + tuning together"""
import sys, collections, io, contextlib
F, P, M = sys.argv[1], tuple(sys.argv[2].split(",")), int(sys.argv[3]) if len(sys.argv) > 3 else 2
sys.argv = ["prow", F, "f0", "--pass", "nothing"]
with contextlib.redirect_stdout(io.StringIO()):
    from prow import core
from pstat import events, dist, norm
C = collections.defaultdict(lambda: [0, 0, 0, 0]); ex = {}
for g, sets in ((0, [f"f{i}" for i in range(10)]), (2, ["d12", "p2"] + [f"d{i}" for i in range(2, 12)])):
    for s in sets:
        for s, c, tops, exp, si, ps, was, now, ctx, own in events(s):
            if not ps.startswith(P): continue
            fin = norm(c[3]); alt = norm("".join(tops[:si]) + was + "".join(tops[si + 1:]))
            if tops[si] != now or fin == alt: continue
            d0 = min(dist(fin, e) for e in exp); d1 = min(dist(alt, e) for e in exp)
            if d0 == d1: continue
            k = (ps,) + core(was, now); C[k][g + (d0 > d1)] += 1
            if d0 > d1: ex.setdefault(k, []).append(c[2].split(" || ")[0])
rows = [(v[1] + v[3] - v[0] - v[2], k, v) for k, v in C.items() if v[1] + v[3] - v[0] - v[2] >= M]
print(len(rows), "pairs; net", sum(r[0] for r in rows))
for n, (ps, x, y), v in sorted(rows, key=lambda r: (-r[0], r[1])): print(f"{ps} {x}→{y} tx +{v[0]}/-{v[1]} d +{v[2]}/-{v[3]} | " + " / ".join(e[:22] for e in ex[ps, x, y][:2]))
