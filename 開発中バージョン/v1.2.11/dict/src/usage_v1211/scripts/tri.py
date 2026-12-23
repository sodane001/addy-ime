r"""tri.py <folder with outputs of a run with triLog=1> <run number> [--feats ...] [--show n] : MS-IME's rendering against Addy's, region by region.
Every T record whose right side is known (one of the two texts is in the right sentence, the other one not) becomes an event; a logistic regression over the sets, cross-validated by set."""
import sys, math, collections, functools, os, random
sys.path.insert(0, r"D:\自作ソフト\Addy IME\開発中バージョン\v1.2.10\tools\sim")
from score import norm as n0
norm = functools.lru_cache(None)(n0)
a = sys.argv[1:]; F = a.pop(0); RUN = a.pop(0); opt = {}
while a:
    k = a.pop(0); opt[k] = a.pop(0) if a and not a[0].startswith("--") else "1"
TUN = [f"d{i}" for i in range(2, 12)]; SETS = ["d12", "p2", "d13"] + TUN
TW = float(opt.get("--tw", "0.5")); L2 = float(opt.get("--l2", "0.003"))
FE = opt.get("--feats", "one,why,use,cost,unM,unA,ctx,fewer,bare,digA,digM,latM,len,kana,cuts").split(",")
isK = lambda c: "\u4e00" <= c <= "\u9fff" or c == "々"
isH = lambda c: "\u3041" <= c <= "\u3096"
isD = lambda c: c in "0123456789０１２３４５６７８９"
isL = lambda c: c.isascii() and c.isalpha() or "Ａ" <= c <= "ｚ"
clip = lambda x, a, b: max(a, min(b, x))
E = []; stat = collections.defaultdict(lambda: [0, 0, 0])
for s in SETS:
    p = F + rf"\{RUN}_{s}.tsv"
    if not os.path.exists(p): continue
    for ln, l in enumerate(open(p, encoding="utf-8")):
        c = l.rstrip("\n").split("\t"); 
        if len(c) < 8: continue
        exp = [norm(e) for e in c[2].split(" || ")]
        for r in c[7].split(";"):
            if not r.startswith("T:"): continue
            q = r[2:].split("|")
            if len(q) != 11 or q[1] == q[2]: continue
            rd, M, A, S, mM, mA, why, used, ctx, use, cd = q
            nM, nA = norm(M), norm(A)
            iM, iA = any(nM in e for e in exp), any(nA in e for e in exp)
            t = stat[s]
            if nM == nA or iM == iA: t[2] += 1; continue
            t[0 if iA else 1] += 1
            E.append((s, iA, used == "A", why, int(use), int(cd), int(mM), int(mA), ctx == "c", M, A, S, rd, c[2].split(" || ")[0] if s != "d13" else ""))
print("events", len(E), {s: v for s, v in stat.items()})


def feat(e):
    s, good, used, why, use, cd, mM, mA, ctx, M, A, S, rd, sent = e
    un = abs(cd) >= 1 << 28 or mM < 0 or mA < 0
    f = {"one": 1.0, "why:" + why: 1.0, "use": clip(use / 1000, -10, 10), "cost": 0.0 if un else clip(cd / 1000, -10, 10), "unM": 1.0 if mM < 0 else 0.0, "unA": 1.0 if mA < 0 else 0.0, "ctx": 1.0 if ctx else 0.0}
    kM, kA = sum(map(isK, M)), sum(map(isK, A))
    f["fewer"] = 1.0 if kA < kM else 0.0; f["more"] = 1.0 if kA > kM else 0.0
    f["bare"] = 1.0 if kA and not any(map(isH, A)) and M and isH(M[-1]) and kM else 0.0
    f["digA"] = 1.0 if any(map(isD, A)) and not any(map(isD, M)) else 0.0; f["digM"] = 1.0 if any(map(isD, M)) and not any(map(isD, A)) else 0.0
    f["latM"] = 1.0 if any(map(isL, M)) and not any(map(isL, A)) else 0.0; f["len"] = clip((len(rd) - 4) / 4, -1, 3)
    f["kana"] = 1.0 if not kM and kA else 0.0
    f["usepos"] = max(0.0, f["use"]); f["costpos"] = max(0.0, f["cost"])
    f["useun"] = f["use"] if un else 0.0
    return {k: v for k, v in f.items() if v and k.split(":")[0] in FE}


def fit(D, it=200):
    w = collections.defaultdict(float); g2 = collections.defaultdict(lambda: 1e-6)
    X = [(feat(e), 1.0 if e[1] else 0.0, TW if e[0] in TUN else 1.0) for e in D]; N = sum(x[2] for x in X)
    for k in range(it):
        G = collections.defaultdict(float)
        for f, y, t in X:
            z = sum(w[n] * v for n, v in f.items()); p = 1 / (1 + math.exp(-clip(z, -30, 30)))
            for n, v in f.items(): G[n] += t * (p - y) * v
        for n in G:
            g = G[n] / N + (0 if n == "one" else L2) * w[n]; g2[n] += g * g; w[n] -= 0.5 * g / math.sqrt(g2[n])
    return w


def z(w, e): return sum(w[n] * v for n, v in feat(e).items())


have = sorted({e[0] for e in E}); grp = lambda s: "dev" if s in ("d12", "p2") else "d13" if s == "d13" else "tun"
res = collections.defaultdict(lambda: [0] * 6); wrong = []
for s in have:
    w = fit([e for e in E if e[0] != s and (e[0] != "d13" or s != "d13")])
    for e in E:
        if e[0] != s: continue
        v = z(w, e); t = res[grp(s)]; t[0] += 1; t[1] += e[1]; t[2] += e[2] == e[1]; t[3] += (v > 0) == e[1]
        t[4] += (v > 0) == e[1] and e[2] != e[1]; t[5] += (v > 0) != e[1] and e[2] == e[1]
        if (v > 0) != e[1]: wrong.append((v, e))
for g, t in res.items(): print(f"{g}: {t[0]} events, A right in {t[1]}; now right {t[2]}, regression {t[3]} (+{t[4]}/-{t[5]}), always A {t[1]}, always M {t[0] - t[1]}")
by = collections.defaultdict(lambda: [0] * 4)
for e in E: t = by[(grp(e[0]), e[3])]; t[0] += 1; t[1] += e[1]; t[2] += e[1] == e[2]
print("by kind (events, A right, now right):", {f"{k[0]}-{k[1]}": tuple(v[:3]) for k, v in sorted(by.items())})
w = fit(E, 400); print("weights", {n: round(v, 2) for n, v in sorted(w.items())})
if "--show" in opt:
    random.seed(1); wrong = [x for x in wrong if grp(x[1][0]) == "dev"]
    for v, e in sorted(wrong, key=lambda x: -abs(x[0]))[:int(opt["--show"])]: print(f"{v:+.1f} {'A' if e[1] else 'M'} right | {e[3]} use {e[4]} cost {e[5]} | {e[12]} M {e[9]} A {e[10]} | {e[13]}")
