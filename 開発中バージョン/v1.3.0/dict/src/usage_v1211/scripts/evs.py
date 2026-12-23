r"""evs.py <folder> : events of all passes -> <folder>\ev.pkl: (group tx/dev/tun, set, pass, good, ctx, own, model, was, now, sentence); prints good/bad by the model gap"""
import sys, collections, pickle
F = sys.argv[1]
sys.argv = ["pstat", F]
import pstat
from pstat import events, dist, norm
S = [("tx", [f"f{i}" for i in range(10)]), ("dev", ["d12", "p2"]), ("tun", [f"d{i}" for i in range(2, 12)])]
E = []
for g, sets in S:
    for s in sets:
        for s, c, tops, exp, si, ps, was, now, ctx, own in events(s):
            m = pstat.MODEL[0]; od = pstat.ODDS[0]
            fin = norm(c[3]); alt = norm("".join(tops[:si]) + was + "".join(tops[si + 1:]))
            if tops[si] != now or fin == alt: continue
            d0 = min(dist(fin, e) for e in exp); d1 = min(dist(alt, e) for e in exp)
            if d0 != d1: E.append((g, s, ps, d0 < d1, ctx, own, m, was, now, c[2].split(" || ")[0], od))
pickle.dump(E, open(F + r"\ev.pkl", "wb"))
B = (-20000, -10000, -5000, -3000, -2000, -1500, -1000, -500, 0, 500, 1000, 1500, 2000, 3000, 5000, 10000, 20000, 95000, 100000)
by = collections.defaultdict(list)
for e in E: by[e[2]].append(e)
for ps, v in sorted(by.items(), key=lambda x: -len(x[1])):
    if len(v) < 25: continue
    print(f"== {ps}", " ".join(f"{g} {sum(1 for x in v if x[0] == g and x[3])}/{sum(1 for x in v if x[0] == g and not x[3])}" for g, _ in S))
    line = []; lo = -10 ** 9
    for hi in B:
        q = [sum(1 for x in v if (x[0] == "tx") == t and x[3] == k and lo <= x[10] < hi) for t in (True, False) for k in (True, False)]
        if any(q): line.append(f"<{hi}: {q[0]}/{q[1]} {q[2]}/{q[3]}")
        lo = hi
    print("   ", " | ".join(line))
