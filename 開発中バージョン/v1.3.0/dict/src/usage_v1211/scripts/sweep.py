"""sweep.py <sim.exe> [--sets a,b] [--ms 0] [--tab folder] [--shipped dict] [--keep tag] [--par 10] tune1 tune2 ...   ("-" = no tune)
Counts of right sentences for each ADDY_TUNE string: dev (d12, p2: were unseen for v1.2.10), tuning sets with leave-one-out tables, per set; +/- against the first tune."""
import sys, os, subprocess, functools, time, tempfile
V = r"D:\自作ソフト\Addy IME\開発中バージョン\v1.2.10"; W = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "v1210")
sys.path.insert(0, V + r"\tools\sim")
from score import norm as n0
norm = functools.lru_cache(None)(n0)
IN = dict(d2="input5", d3="input7", d4="input9", d5="input11", d6="input13", d7="input15", d8="input17", d9="input18", d10="input19", d11="input20", d12="input22", p2="input_blind_p2", dn="input_num", full1="input", full2="input2", full3="input3",
          c4="input4", c6="input6", c7="input8", c8="input10", c9="input12", c10="input14", c11="input16", c12="input21", c13="input23")
a = sys.argv[1:]; sim = a.pop(0); sets = "d12,p2,d11,d10,d9,d8,d7,d6,d5,d4,d3,d2"; ms = "0"; tab = W + r"\lW"; shipped = V + r"\dict"; keep = None; par = 10; tunes = []; fill = False; inp = V + r"\tools\sim"
while a:
    x = a.pop(0)
    if x == "--sets": sets = a.pop(0)
    elif x == "--ms": ms = a.pop(0)
    elif x == "--tab": tab = a.pop(0)
    elif x == "--shipped": shipped = a.pop(0)
    elif x == "--keep": keep = a.pop(0)
    elif x == "--par": par = int(a.pop(0))
    elif x == "--fill": fill = True
    else: tunes.append("" if x == "-" else x)
sets = sets.split(","); work = tempfile.mkdtemp(prefix="sw_", dir=os.path.dirname(os.path.abspath(__file__))) if not keep else keep; os.makedirs(work, exist_ok=True)
if ms == "1" and (not os.environ.get("ADDY_MSCACHE") or fill): par = 1
TX = os.environ.get("TXDIR", os.path.dirname(os.path.abspath(__file__)) + r"\tx")
if "tx" in sets: i = sets.index("tx"); sets[i:i + 1] = [f"f{k}" for k in range(10)]
FO = {f"f{k}": k for k in range(10)}; UN0 = ("d12", "p2", "d13", "c14")
def path(s):
    if s in FO: return f"{TX}\\{s}.tsv"
    if s in ("d13", "c14"): return V.replace("v1.2.10", "v1.2.11") + r"\tools\sim" + ("\\input24.tsv" if s == "d13" else "\\input25.tsv")
    p = f"{inp}\\{IN.get(s, s)}.tsv"
    return p if os.path.exists(p) else s
jobs = [(t, s) for t in range(len(tunes)) for s in sets]; run = []; t0 = time.time()
for t, s in jobs:
    while len([p for p in run if p.poll() is None]) >= par: time.sleep(0.05)
    d = f"{tab}\\{s}" if os.path.exists(f"{tab}\\{s}\\addy_use.bin") else shipped
    if s in FO: d = f"{tab}\\k{FO[s]}" if os.path.exists(f"{tab}\\k{FO[s]}\\addy_use.bin") else f"{TX}\\k{FO[s]}"
    elif s in UN0 and os.path.exists(f"{tab}\\ship\\addy_use.bin"): d = f"{tab}\\ship"
    env = dict(os.environ, ADDY_TUNE=tunes[t]) if tunes[t] else {k: v for k, v in os.environ.items() if k != "ADDY_TUNE"}
    run.append(subprocess.Popen([sim, d, path(s), f"{work}\\{t}_{s}.tsv", ms], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, creationflags=0x4000))
for p in run:
    e = p.communicate()[1]
    if p.returncode: print("exit", p.returncode, e[:300])
    elif e: print(e.decode("mbcs", "replace")[:300])
def right(t, s): return [any(norm(e) == norm(c[3]) for e in c[2].split(" || ")) for c in (l.rstrip("\n").split("\t") for l in open(f"{work}\\{t}_{s}.tsv", encoding="utf-8"))]
base = {}; 
for t, tune in enumerate(tunes):
    line = []; tot = {}
    for s in sets:
        r = right(t, s); b = base.setdefault(s, r); w = sum(x and not y for x, y in zip(r, b)); l = sum(y and not x for x, y in zip(r, b))
        g = s if s in ("d13", "c14") else "dev" if s in ("d12", "p2") else "tx" if s in FO else "tun"; q = tot.setdefault(g, [0, 0, 0, 0]); q[0] += sum(r); q[1] += len(r); q[2] += w; q[3] += l; line.append(f"{s} {sum(r)}")
    print(" | ".join(f"{g} {q[0]}/{q[1]} (+{q[2]}/-{q[3]})" for g, q in tot.items()), "|", tune or "-", "|", " ".join(line), flush=True)
if not keep:
    import shutil; shutil.rmtree(work, ignore_errors=True)
print(f"{time.time() - t0:.0f} s")