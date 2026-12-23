"""pstat.py <folder> [--show pass[,pass] [--set d12,p2] [--bad|--good]] : what each pass made better or worse (records P: of sim, passLog=1)."""
import sys, os, functools, collections
V = r"D:\自作ソフト\Addy IME\開発中バージョン\v1.2.10"; sys.path.insert(0, V + r"\tools\sim")
from score import norm as n0
norm = functools.lru_cache(None)(n0)
a = sys.argv[1:]; F = a.pop(0); show = None; sets = "d12,p2,d2,d3,d4,d5,d6,d7,d8,d9,d10,d11"; kind = "both"; lim = 60; pre = "0"
while a:
    x = a.pop(0)
    if x == "--show": show = a.pop(0).split(",")
    elif x == "--set": sets = a.pop(0)
    elif x == "--bad": kind = "bad"
    elif x == "--good": kind = "good"
    elif x == "--lim": lim = int(a.pop(0))
    elif x == "--pre": pre = a.pop(0)


def dist(x, y):
    if x == y: return 0
    p = list(range(len(y) + 1))
    for i, c in enumerate(x, 1):
        q = [i]
        for j, d in enumerate(y, 1): q.append(min(p[j] + 1, q[-1] + 1, p[j - 1] + (c != d)))
        p = q
    return p[-1]


ODDS = [99999]  # the ranker's log odds * 1000 for the change (99999 = unknown)
MODEL = [0]  # the model gap of the event just yielded


def events(s):
    for ln in open(f"{F}\\{pre}_{s}.tsv", encoding="utf-8"):
        c = ln.rstrip("\n").split("\t")
        if len(c) < 8 or "P:" not in c[7]: continue
        tops = [x.split("{")[0].split("/")[0] if not x.startswith(("/", "{")) else x[0] for x in c[6].split(" || ")]
        if "".join(tops) != c[3]:
            # a candidate with '{' or '/' in it: fall back on the clause texts
            continue
        exp = [norm(e) for e in c[2].split(" || ")]
        for r in c[7].split(";"):
            if not r.startswith("P:"): continue
            f = r[2:].split("|")
            if len(f) not in (7, 8, 9): continue
            si = int(f[0]); MODEL[0] = int(f[7]) if len(f) > 7 else 0; ODDS[0] = int(f[8]) if len(f) > 8 else 99999; yield s, c, tops, exp, si, f[2], f[3], f[4], int(f[5]), int(f[6])


if __name__ == "__main__":
    T = collections.defaultdict(lambda: [0] * 6); ex = []
    for s in sets.split(","):
        g = 0 if s in ("d12", "p2") else 3
        for s, c, tops, exp, si, ps, was, now, ctx, own in events(s):
            fin = norm(c[3]); alt = norm("".join(tops[:si]) + was + "".join(tops[si + 1:]))
            if tops[si] != now or fin == alt: T[ps][g + 2] += 1; continue
            d0 = min(dist(fin, e) for e in exp); d1 = min(dist(alt, e) for e in exp)
            k = 0 if d0 < d1 else 1 if d0 > d1 else 2
            T[ps][g + k] += 1
            if show and (ps in show or show == ["all"]) and k < 2 and (kind == "both" or (kind == "bad") == (k == 1)): ex.append((s, ps, "+-"[k], was, now, ctx, own, d0, c[2].split(" || ")[0]))
    print(f"{'pass':10} dev: better worse same | tuning: better worse same")
    for ps, v in sorted(T.items(), key=lambda x: -sum(x[1])): print(f"{ps:10} {v[0]:6} {v[1]:6} {v[2]:6} | {v[3]:6} {v[4]:6} {v[5]:6}")
    for e in ex[:lim]: print(*e, sep=" | ")
