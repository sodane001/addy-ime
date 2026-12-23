r"""lr2.py <folder> <pass prefixes> [--feats a,b,...] [--pick] : logistic regression "is this change right?" with the ranker's odds
Training: tx + dev + tuning (weights tunw for tuning events); cross-validation over tx folds. Prints weights for RuleTrust.h."""
import sys, math, pickle, collections
a = sys.argv[1:]; F = a.pop(0); P = tuple(a.pop(0).split(","))
opt = {}
while a:
    k = a.pop(0); opt[k] = a.pop(0) if a and not a[0].startswith("--") else "1"
E = [e for e in pickle.load(open(F + r"\ev.pkl", "rb")) if e[2].startswith(P)]
FE = opt.get("--feats", "one,ps,ctx,own,mod,mod3,unr,od,odn,odu").split(","); L2 = float(opt.get("--l2", "0.002")); TW = float(opt.get("--tw", "1"))


def feat(e):
    g, s, ps, good, ctx, own, m, was, now, sent, od = e
    clip = lambda x, a, b: max(a, min(b, x))
    un = m > 80000; ua = m < -80000; mm = 0.0 if un or ua else clip(m / 1000, -3, 6)
    known = abs(od) < 95000; o = clip(od / 1000, -8, 8) if known else 0.0
    f = {"one": 1.0, "ps:" + ps: 1.0, "ctx": clip(ctx / 1000, -4, 4), "own": clip(own / 1000, -4, 4), "mod": mm, "mod3": max(0.0, mm - 3.0), "unr": 1.0 if un else 0.0,
         "od": o, "odn": min(0.0, o + 2.0), "odu": 0.0 if known else 1.0, "ctxu": 0.0 if known else clip(ctx / 1000, -4, 4), "ownu": 0.0 if known else clip(own / 1000, -4, 4)}
    return {k: v for k, v in f.items() if v and k.split(":")[0] in FE}


def fit(D, it=250):
    w = collections.defaultdict(float); g2 = collections.defaultdict(lambda: 1e-6)
    X = [(feat(e), 1.0 if e[3] else 0.0, TW if e[0] == "tun" else 1.0) for e in D]; N = sum(x[2] for x in X)
    for k in range(it):
        G = collections.defaultdict(float)
        for f, y, t in X:
            z = sum(w[n] * v for n, v in f.items()); p = 1 / (1 + math.exp(-max(-30, min(30, z))))
            for n, v in f.items(): G[n] += t * (p - y) * v
        for n in G:
            g = G[n] / N + (0 if n == "one" else L2) * w[n]; g2[n] += g * g; w[n] -= 0.5 * g / math.sqrt(g2[n])
    return w


def z(w, e): return sum(w[n] * v for n, v in feat(e).items())


tx = [e for e in E if e[0] == "tx"]; rest = [e for e in E if e[0] != "tx"]
print(len(tx), "tx events,", sum(e[3] for e in tx), "good;", len(rest), "others,", sum(e[3] for e in rest), "good")
tot = collections.defaultdict(lambda: [0, 0]); ll = 0
for k in range(10):
    w = fit([e for e in E if e[1] != f"f{k}"], 120)
    for e in tx:
        if e[1] != f"f{k}": continue
        v = z(w, e); p = 1 / (1 + math.exp(-v)); ll -= math.log(max(1e-9, p if e[3] else 1 - p))
        for t in (-1.0, -0.5, 0.0, 0.5):
            if v < t: tot[t][0 if e[3] else 1] += 1
print(f"cross-validated on tx: loss {ll / max(1, len(tx)):.4f}; good lost / bad fixed:", {t: f"{v[0]}/{v[1]} = +{v[1] - v[0]}" for t, v in tot.items()})
sets = sorted({e[1] for e in rest}); q = [0, 0, 0, 0]
for s in sets:
    w = fit([e for e in E if e[1] != s], 120)
    for e in rest:
        if e[1] == s and z(w, e) < 0: q[(0 if e[0] == "dev" else 2) + (0 if e[3] else 1)] += 1
print(f"dev good lost / bad fixed {q[0]}/{q[1]}, tuning {q[2]}/{q[3]}")
w = fit(E, 400)
print("weights", {n: round(v, 2) for n, v in sorted(w.items())})
