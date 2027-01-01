r"""Addy IME v1.2.11: typing clause by clause (文節ごとの変換) and single words, measured on the sentences of tools\sim.

  python -I -X utf8 clause.py build                                          units.exe (this version's word model), clausesim.exe
  python -I -X utf8 clause.py build <ime_core folder of another version> <exe name>   e.g. ..\..\..\v1.2.9\src\ime_core clausesim_v129.exe
  python -I -X utf8 clause.py prepare d10,d11                                cuts the sentences into clauses and nouns
  python -I -X utf8 clause.py run clausesim.exe v1210 left d10,d11 [--tables folder] [--ms 1]
  python -I -X utf8 clause.py score v129 v1210 left d10,d11 [--list 40]

Kinds: left  = every clause after the clauses before it were committed (correctly), as when a sentence is typed and converted
               piece by piece; the engine gets the text before it (DictionaryEngine::leftText)
       alone = the same clauses with nothing known around them
       noun  = the nouns of the clauses (without their particles), nothing known around them
       cut   = the clauses as after they were cut anew with Shift + arrow keys (converted without looking for clauses first)
Texts are compared as score.py compares sentences (ゴミ = ごみ, 子供 = 子ども). score prints how often the expected text is the
first candidate, among the first 3, 5 and 9, and what was fixed / broken against the first tag.
--units: path of the common segmentation tool used by prepare
--dict: dictionary directory to use for run, e.g. ../v1.3.7/dict
--tables: a folder with one dictionary folder per set (d10\*.bin, d11\*.bin: usage tables built without the set, tools\sim\loso.ps1);
          without it dict\ is used, whose usage table knows the sentences of d2 - d11 and full1 - 3.
Files go to work\ (or the folder in the environment variable ADDY_CLAUSE_WORK). The sets kept for checking (d13, c4 - c14)
are only counted: nothing made from them is ever shown.
"""
import functools, os, re, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
SIM = os.path.join(ROOT, "tools", "sim")
WORK = os.environ.get("ADDY_CLAUSE_WORK") or os.path.join(HERE, "work")
FILES = dict(d2="input5", d3="input7", d4="input9", d5="input11", d6="input13", d7="input15", d8="input17", d9="input18", d10="input19",
             d11="input20", dn="input_num", full1="input", full2="input2", full3="input3", d12="input22", p2="input_blind_p2",
             c4="input4", c6="input6", c7="input8", c8="input10", c9="input12", c10="input14", c11="input16", c12="input21", c13="input23", d13="input24", c14="input25")
CHECK_ONLY = {"d13"} | {f"c{n}" for n in range(4, 15)}
KINDS = ("left", "alone", "noun", "cut")
INPUT = lambda kind: "left" if kind == "cut" else kind
KANA = re.compile(r"[ぁ-んー]+")
PIECE = "\x1f"  # between two pieces of the text before (DictionaryEngine::kPiece)


def compile_exe(source, exe, core, defines=()):
    env = dict(os.environ)
    cmd = ["x86_64-w64-mingw32-g++", "-std=c++17", "-O2", "-DUNICODE", "-D_UNICODE", "-municode", "-static", *defines, "-I", core,
           os.path.join(HERE, source), "-o", os.path.join(HERE, exe), "-lole32", "-loleaut32", "-luuid", "-luser32", "-ladvapi32", "-lshell32"]
    subprocess.run(cmd, check=True, env=env)
    print("built", exe)


def build(args):
    core = os.path.join(ROOT, "src", "ime_core")
    if args:  # another version: before v1.2.10 there is no text before the clause (leftText)
        h = open(os.path.join(args[0], "Dictionary.h"), encoding="utf-8-sig").read()
        compile_exe("clausesim.cpp", args[1], os.path.abspath(args[0]), [d for d, w in (("-DHAS_LEFT", "leftText"), ("-DHAS_PIECES", "leftPieces")) if w in h])
    else:
        compile_exe("units.cpp", "units.exe", core)
        compile_exe("clausesim.cpp", "clausesim.exe", core, ["-DHAS_LEFT", "-DHAS_PIECES"])


def parts_of_speech():
    ids = {}
    for l in open(os.path.join(ROOT, "dict", "src", "mozc_oss", "id.def"), encoding="utf-8"):
        l = l.rstrip("\n")
        if l and not l.startswith("#"):
            a, b = l.split(" ", 1)
            ids[int(a)] = b.split(",")
    return ids


def prepare(sets, unit_exe=None):
    os.makedirs(WORK, exist_ok=True)
    ids = parts_of_speech()
    for s in sets:
        units = os.path.join(WORK, f"units_{s}.txt")
        subprocess.run([unit_exe or os.path.join(HERE, "units.exe"), os.path.join(ROOT, "dict"), os.path.join(SIM, FILES[s] + ".tsv"), units], check=True, stdout=subprocess.DEVNULL)
        clauses, nouns = [], []
        for l in open(units, encoding="utf-8"):
            left = full = fullr = ""
            for seg in l.rstrip("\n").split("\t"):
                p = seg.split("|")
                if len(p) < 2: continue
                r, x, tail = p[0], p[1], ""
                while r and x and r[-1] == x[-1] and not KANA.match(r[-1]): tail, r, x = r[-1] + tail, r[:-1], x[:-1]  # 、 。 ！
                if len(r) >= 2 and KANA.fullmatch(r): clauses.append((r, x, left, full, fullr))
                left = x + tail
                if full: full, fullr = full + PIECE, fullr + PIECE
                full += left
                fullr += r + tail
                r = x = ""
                noun = False
                for w in p[3:]:
                    a = w.split(",")
                    if len(a) != 3: break
                    f = ids.get(int(a[2]), ["?"] * 7)
                    if f[0] not in ("名詞", "接頭詞") or f[1] in ("非自立", "代名詞"): break
                    r, x, noun = r + a[0], x + a[1], noun or f[0] == "名詞"
                if noun and len(r) >= 2 and KANA.fullmatch(r): nouns.append((r, x, "", ""))
        for kind, rows in (("left", clauses), ("alone", [(r, x, "", "") for r, x, *_ in clauses]), ("noun", nouns)):
            with open(os.path.join(WORK, f"{kind}_{s}.tsv"), "w", encoding="utf-8", newline="\n") as f:
                for row in rows: f.write("\t".join(row) + "\n")
        print(s, len(clauses), "clauses,", len(nouns), "nouns")


def run(exe, tag, kind, sets, tables, ms, dictionary=None):
    jobs = []
    for s in sets:
        folder = os.path.join(tables, s) if tables else dictionary or os.path.join(ROOT, "dict")
        cmd = [exe if os.path.isabs(exe) else os.path.join(HERE, exe), folder, os.path.join(WORK, f"{INPUT(kind)}_{s}.tsv"), os.path.join(WORK, f"out_{tag}_{kind}_{s}.tsv"), ms, *(["cut"] if kind == "cut" else [])]
        if ms == "1": subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL)  # MS-IME serves one conversion at a time
        else: jobs.append(subprocess.Popen(cmd, stdout=subprocess.DEVNULL))
    for j in jobs:
        if j.wait(): sys.exit("the simulator failed")


def score(base, tag, kind, sets, show):
    sys.path.insert(0, SIM)
    from score import norm as score_norm
    norm = functools.lru_cache(None)(score_norm)
    if show and CHECK_ONLY & set(sets): sys.exit("d13 and c4 - c14 are only counted")
    read = lambda p: [l.rstrip("\n").split("\t") for l in open(os.path.join(WORK, p), encoding="utf-8")]
    n, fixed, broken, top = 0, [], [], {base: [0] * 4, tag: [0] * 4}
    for s in sets:
        want = read(f"{INPUT(kind)}_{s}.tsv")
        out = {t: read(f"out_{t}_{kind}_{s}.tsv") for t in (base, tag)}
        if any(len(rows) != len(want) or any(len(r) < 2 or not r[0] for r in rows) for rows in out.values()):
            raise ValueError(f"missing output for {s}/{kind}")
        for i, row in enumerate(want):
            e, first = norm(row[1]), {}
            for t in (base, tag):
                o = out[t][i]
                cands = [norm(c) for c in o[2].split("|")] if len(o) > 2 and o[2] else [norm(o[0])]
                for k, most in enumerate((1, 3, 5, 9)): top[t][k] += e in cands[:most]
                first[t] = cands[0] == e
            n += 1
            if first[base] != first[tag]: (fixed if first[tag] else broken).append(f"[{row[2][-8:]}]{out[base][i][0]}→{out[tag][i][0]}")
    for t in dict.fromkeys((base, tag)):
        print(f"{t:10} {kind:6} {n}  " + "  ".join(f"top{m} {x} = {100 * x / n:.2f}%" for m, x in zip((1, 3, 5, 9), top[t])))
    print(f"fixed {len(fixed)}, broken {len(broken)}")
    if show:
        for name, rows in (("FIXED", fixed), ("BROKEN", broken)): print(name, "  ".join(rows[::max(1, len(rows) // show)][:show]))


def main(argv):
    opts = {}
    for name in ("--tables", "--ms", "--list", "--dict", "--units"):
        if name in argv:
            i = argv.index(name)
            opts[name] = argv[i + 1]
            del argv[i:i + 2]
    cmd, args = argv[0] if argv else "", argv[1:]
    if cmd == "build": build(args)
    elif cmd == "prepare" and len(args) == 1: prepare(args[0].split(","), opts.get("--units"))
    elif cmd == "run" and len(args) == 4 and args[2] in KINDS: run(args[0], args[1], args[2], args[3].split(","), opts.get("--tables"), opts.get("--ms", "0"), opts.get("--dict"))
    elif cmd == "score" and len(args) == 4 and args[2] in KINDS: score(args[0], args[1], args[2], args[3].split(","), int(opts.get("--list", 0)))
    else: sys.exit(__doc__)


if __name__ == "__main__":
    main(sys.argv[1:])
