r"""Addy IME v1.3.8: ways of typing that the sentences of tools\sim do not cover - numbers typed with the digit keys, English words
inside a Japanese sentence, a capital typed by mistake, personal learning, typing key by key, talking to the engine server.

  python -I -X utf8 input.py build                                    the programs for this version (tag v138)
  python -I -X utf8 input.py build ..\..\..\v1.3.7\src\ime_core v137  the same for another version (with its own dict folder)
  python -I -X utf8 input.py prepare                                  makes the inputs out of the sentences of tools\sim
  python -I -X utf8 input.py digits v137 v138                        3じにえきのまえであう -> 3時に駅の前で会う
  python -I -X utf8 input.py english v137 v138                       Exceldehyouwotsukuru -> Excelで表を作る
  python -I -X utf8 input.py slips v137 v138                         Kyouhasamui: the same result as kyouhasamui?
  python -I -X utf8 input.py learning v137 v138                      sentences converted after half of the set was typed and committed
  python -I -X utf8 input.py scenarios v137 v138                     one choice from the list, then another sentence with the word
  python -I -X utf8 input.py forms v137 v138                         everyday words in all their forms (makeforms.py), alone and after an object
  python -I -X utf8 input.py keys v138                               every sentence key by key with the live preview: nothing may throw
  python -I -X utf8 input.py server                                   starts this version's engine under another name and talks to it
  python -I -X utf8 input.py preview                                  runs the text service with a mock TSF context and an isolated engine

Options: --sets "d10,d11"   --ms 1 (with MS-IME; one conversion at a time)   --tables <folder>   --list 40 (what the last tag has
wrong that the first one had right; never for d12 and p2)   --modes none,careless,careful (learning)   --jobs 4 (programs at a time)
--every 12 (forms: one of 12 rows, for --ms 1)
--tables: a folder with one dictionary folder per set (usage tables built without the set, tools\sim\loso.ps1). Without it the
shipped usage table is used, which knows the sentences of d2 - d11 and full1 - 3: their results are then too good.
ADDY_TUNE ("learn1210=0") is passed on to the programs. The first tag is what the others are compared with.
Files go to work\ (or the folder in the environment variable ADDY_INPUT_WORK). Personal files are read and written there only.
"""
import collections, concurrent.futures, functools, json, os, re, shutil, subprocess, sys, time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
SIM = os.path.join(ROOT, "tools", "sim")
WORK = os.environ.get("ADDY_INPUT_WORK") or os.path.join(HERE, "work")
FILES = dict(d2="input5", d3="input7", d4="input9", d5="input11", d6="input13", d7="input15", d8="input17", d9="input18", d10="input19",
             d11="input20", dn="input_num", full1="input", full2="input2", full3="input3", d12="input22", p2="input_blind_p2")
TUNING, FULL, UNSEEN = [f"d{i}" for i in range(2, 12)], ["full1", "full2", "full3"], ["d12", "p2"]  # UNSEEN: counts only
GROUPS = (("tuning", TUNING), ("numbers", ["dn"]), ("full", FULL), ("unseen", UNSEEN))
LIBS = ["-lole32", "-loleaut32", "-luuid", "-luser32", "-ladvapi32", "-lshell32"]
sys.path[:0] = [SIM, HERE]
from score import norm as score_norm

path = lambda *p: os.path.join(WORK, *p)
norm = functools.lru_cache(None)(lambda t: score_norm(t).replace("ヶ月", "か月").replace("カ月", "か月").replace("ケ月", "か月").replace("ヶ所", "か所").replace("％", "%").replace("ｰ", "ー"))


def read(p):
    with open(p, encoding="utf-8") as f: return [l.rstrip("\n").split("\t") for l in f]


def write(p, rows):
    with open(p, "w", encoding="utf-8", newline="\n") as f: f.writelines("\t".join(r) + "\n" for r in rows)


def compiler(source, exe, core, *more):
    cmd = ["x86_64-w64-mingw32-g++", "-std=c++17", "-O2", "-DUNICODE", "-D_UNICODE", "-municode", "-static", "-I", core, source, "-o", exe, *LIBS, *more]
    return subprocess.Popen(cmd)


def build(args):
    os.makedirs(WORK, exist_ok=True)
    core, tag = (os.path.abspath(args[0]), args[1]) if args else (os.path.join(ROOT, "src", "ime_core"), "v138")
    jobs = [compiler(os.path.join(HERE, f"{n}.cpp"), path(f"{n}_{tag}.exe"), core) for n in ("inputsim", "typist")]
    if any([j.wait() for j in jobs]): sys.exit("the compiler failed")
    known = json.load(open(path("versions.json"), encoding="utf-8")) if os.path.exists(path("versions.json")) else {}
    known[tag] = os.path.normpath(os.path.join(core, "..", "..", "dict"))
    json.dump(known, open(path("versions.json"), "w", encoding="utf-8"), ensure_ascii=False)
    print("built", tag, "with", known[tag])


def prepare():
    import makeinput
    os.makedirs(WORK, exist_ok=True)
    count = collections.Counter()
    for s, f in FILES.items():
        rows = [r for r in read(os.path.join(SIM, f + ".tsv")) if len(r) >= 3 and not r[0].startswith("holdout") and not (len(r) > 3 and r[3].startswith("holdout"))]
        out = collections.defaultdict(list)
        for i, r in enumerate(rows):
            alts = r[2].split(" || ")
            out["digits"].append(s not in FULL and makeinput.digit_row(r[1], alts))
            out["english"].append(s != "dn" and makeinput.english_row(r[1], alts))
            slip = s in TUNING and i % 12 == 0 and makeinput.slip_row(r[0], r[2])
            if slip: out["slips"].append(slip[0]); out["plain"].append(slip[1])
        if s in TUNING: out["half1"], out["half2"] = rows[0::2], rows[1::2]
        for kind, found in out.items():
            found = [r for r in found if r]
            if found: write(path(f"{kind}_{s}.tsv"), found); count[kind] += len(found)
    print("  ".join(f"{k} {n}" for k, n in count.items()))


class Tests:
    def __init__(self, tags, opts):
        self.known = json.load(open(path("versions.json"), encoding="utf-8")); self.tags = tags; self.ms = opts.get("--ms", "0"); self.tables = opts.get("--tables")
        self.sets = opts["--sets"].split(",") if "--sets" in opts else None; self.show = int(opts.get("--list", 0)); self.modes = opts.get("--modes", "none,careless,careful").split(","); self.every = int(opts.get("--every", 1))
        if unknown := sorted(set(tags) - self.known.keys()):
            raise SystemExit(f'Unknown build tags {unknown}. Build each version first. In PowerShell, quote lists like --sets "dn,p2".')
        if self.sets and not set(self.sets).issubset(FILES):
            raise SystemExit('Unknown data set. Valid names are ' + ', '.join(FILES))
        self.pool = concurrent.futures.ThreadPoolExecutor(1 if self.ms == "1" else int(opts.get("--jobs", max(2, (os.cpu_count() or 4) - 4))))

    def dicts(self, tag, s):
        d = self.known[tag]
        return os.path.join(self.tables, s) if self.tables and s in TUNING + FULL and os.path.exists(os.path.join(d, "addy_use.bin")) else d

    def names(self, kind): return [s for s in FILES if os.path.exists(path(f"{kind}_{s}.tsv")) and (not self.sets or s in self.sets)]

    def simulate(self, tag, s, source, out, *what, data=None):
        """runs inputsim and returns what it printed"""
        env = dict(os.environ, ADDY_DATA=data or path("nobody")); os.makedirs(env["ADDY_DATA"], exist_ok=True)
        r = subprocess.run([path(f"inputsim_{tag}.exe"), self.dicts(tag, s), source, out, self.ms, *what], env=env, capture_output=True, text=True)
        if r.returncode: raise SystemExit(f"inputsim_{tag} failed for {s}: {r.stderr[:300]}")
        return r.stdout

    def results(self, kind):
        def one(job):
            tag, s = job; out = path(f"out_{tag}_{self.ms}_{kind}_{s}.tsv")
            self.simulate(tag, s, path(f"{kind}_{s}.tsv"), out, "text")
            return job, [r[0] for r in read(out)]
        return dict(self.pool.map(one, [(t, s) for t in self.tags for s in self.names(kind)]))

    def compare(self, kind, word=None):
        """digits, english: right sentences per group of sets, against the first tag; `word`: also how often the typed word is kept"""
        got = self.results(kind); want = {s: read(path(f"{kind}_{s}.tsv")) for s in self.names(kind)}; low = str.lower if word else str
        ok = {(t, s): [low(norm(x)) in [low(norm(e)) for e in r[2].split(" || ")] for x, r in zip(rows, want[s])] for (t, s), rows in got.items()}
        for t in self.tags:
            line = f"{t:10}"
            for name, sets in GROUPS:
                sets = [s for s in sets if s in want]
                if not sets: continue
                a, b = ([x for s in sets for x in ok[k, s]] for k in (self.tags[0], t))
                line += f" | {name} {sum(b)}/{len(b)} = {100 * sum(b) / len(b):.1f}% +{sum(y and not x for x, y in zip(a, b))}/-{sum(x and not y for x, y in zip(a, b))}"
                if word: k = [word(r, x) for s in sets for r, x in zip(want[s], got[t, s])]; line += f" (word kept {100 * sum(k) / len(k):.1f}%)"
            print(line)
        lost = [f"- {s} {r[2].split(' || ')[0]} | {x}" for s in want if s not in UNSEEN for r, x, p, q in zip(want[s], got[self.tags[-1], s], ok[self.tags[0], s], ok[self.tags[-1], s]) if p and not q]
        if self.show: print("\n".join(lost[:self.show]))

    def digits(self): self.compare("digits")

    def english(self):
        words = lambda t: [w.lower() for w in re.findall(r"[A-Za-z]+", t)]
        self.compare("english", lambda row, text: words(row[2].split(" || ")[0])[0] in words(text))

    def slips(self):
        plain, slip = self.results("plain"), self.results("slips")
        for t in self.tags:
            pairs = [p for s in self.names("slips") for p in zip(plain[t, s], slip[t, s], read(path(f"slips_{s}.tsv")))]; same = sum(a == b for a, b, _ in pairs)
            print(f"{t:10} {same} of {len(pairs)} as without the capital ({100 * same / len(pairs):.1f}%)")
        if self.show: print("\n".join([f"- {r[0][:50]} | {b}" for a, b, r in pairs if a != b][:self.show]))

    def forms(self):
        """--list: what the last tag has wrong and the first had right; one form of a word is enough to make a rule look bad"""
        import makeforms
        want = makeforms.rows()[::self.every]; parts = max(1, self.pool._max_workers); size = -(-len(want) // parts); chunks = [want[i:i + size] for i in range(0, len(want), size)]
        for i, c in enumerate(chunks): write(path(f"forms_{i}.tsv"), [("-", r, x) for _, r, x in c])
        def one(job):
            t, i = job; out = path(f"out_{t}_{self.ms}_forms_{i}.tsv"); self.simulate(t, "", path(f"forms_{i}.tsv"), out, "text")
            return [r[0] for r in read(out)]
        jobs = [(t, i) for t in self.tags for i in range(len(chunks))]; got = collections.defaultdict(list)
        for (t, _), rows in zip(jobs, self.pool.map(one, jobs)): got[t] += rows
        ok = {t: [makeforms.same(x, w[2], score_norm) for x, w in zip(got[t], want)] for t in self.tags}; kinds = [*dict.fromkeys(w[0] for w in want), "all"]
        for k in kinds:
            for t in self.tags:
                a, b = ([x for x, w in zip(ok[q], want) if k in (w[0], "all")] for q in (self.tags[0], t))
                print(f"{k:13} {t:10} {sum(b)}/{len(b)} = {100 * sum(b) / len(b):.1f}% +{sum(y and not x for x, y in zip(a, b))}/-{sum(x and not y for x, y in zip(a, b))}")
        first, last = self.tags[0], self.tags[-1]
        lost = [f"{w[0]} {w[1]}: {x} > {y}" for w, x, y, p, q in zip(want, got[first], got[last], ok[first], ok[last]) if p and not q]
        if self.show: print("\n".join(lost[:self.show]))

    def learning(self):
        """none = without learning; careless = the first half of the set typed and committed as shown; careful = wrong clauses corrected
        from the list. Always tested on the second half."""
        sets = self.names("half2")
        if not sets:
            raise SystemExit("No learning test rows. Run prepare and select saved halves from d2 through d11.")
        def one(job):
            t, m, s = job; out = path(f"out_{t}_{self.ms}_{m}_{s}.tsv"); data = path(f"data_{t}_{self.ms}_{m}_{s}"); shutil.rmtree(data, ignore_errors=True)
            info = self.simulate(t, s, path(f"half2_{s}.tsv"), out, "learn", *(["0"] if m == "none" else ["1", path(f"half1_{s}.tsv"), "1" if m == "careful" else "0"]), data=data)
            return job, [norm(r[3]) in [norm(e) for e in r[2].split(" || ")] for r in read(out)], [int(x) for x in info.split()]
        done = list(self.pool.map(one, [(t, m, s) for t in self.tags for m in self.modes for s in sets])); ok = {j: v for j, v, _ in done}
        for t in self.tags:
            for m in self.modes:
                a, b = ([x for s in sets for x in ok[k + (s,)]] for k in ((self.tags[0], self.modes[0]), (t, m)))
                info = [i for j, _, i in done if j[:2] == (t, m) and i]; more = "  typed %d, corrected %d, not in the list %d" % tuple(map(sum, zip(*info))) if info else ""
                print(f"{t:10} {m:9} {sum(b)}/{len(b)} = {100 * sum(b) / len(b):.1f}% +{sum(y and not x for x, y in zip(a, b))}/-{sum(x and not y for x, y in zip(a, b))}{more}")

    def scenarios(self):
        """keep: the choice should carry over to the second sentence; other: it should not. The spelling is the point: compared strictly."""
        def one(job):
            t, f = job; out = path(f"out_{t}_{self.ms}_scenarios_{f}.tsv"); self.simulate(t, "", os.path.join(HERE, f"scenarios_{f}.tsv"), out, "scenarios", data=path(f"data_{t}_{self.ms}_scenarios_{f}"))
            return job, read(out)
        for (t, f), rows in self.pool.map(one, [(t, f) for t in self.tags for f in ("keep", "other")]):
            print(f"{t} {f}")
            for k in [*dict.fromkeys(r[0] for r in rows), "all"]:
                q = [r for r in rows if k in (r[0], "all")]; c = [r for r in q if r[1] == "chosen"]
                print(f"  {k:9} {len(q):4}: right at once {sum(r[1] == 'right' for r in q):4}, not in the list {sum(r[1] == 'not in list' for r in q):3}, chosen {len(c):4}; second sentence right before {sum(r[3] == r[2] for r in c):4}, after {sum(r[4] == r[2] for r in c):4}")

    def keys(self):
        """sentences, digits, English words, capitals; after the sentence before"""
        jobs = [(t, os.path.join(SIM, f + ".tsv"), 4 if s in FULL else 1) for t in self.tags for s, f in FILES.items() if not self.sets or s in self.sets]
        jobs += [(t, path(f"{k}_{s}.tsv"), 1) for t in self.tags for k in ("digits", "english", "slips") for s in self.names(k)]
        def one(job):
            t, f, nth = job
            r = subprocess.run([path(f"typist_{t}.exe"), self.known[t], f, str(nth), "0", "1", "0", self.ms], env=dict(os.environ, ADDY_DATA=path("nobody")), capture_output=True, text=True)
            m = re.match(r"(\d+) keys, (\d+) threw, prediction shown (\d+)", r.stdout)
            if r.returncode or not m or not int(m[1]):
                raise RuntimeError(f"no result: {t} {os.path.basename(f)} exit {r.returncode} {r.stderr[:200]}")
            return t, [int(x) for x in m.groups()]
        total = collections.defaultdict(lambda: [0, 0, 0])
        for t, n in self.pool.map(one, jobs): total[t] = [a + b for a, b in zip(total[t], n)]
        for t, n in total.items(): print(f"{t:10} {n[0]} keys, {n[1]} threw, {n[2]} times a prediction as the first candidate")
        if not total or any(n[1] for n in total.values()):
            raise RuntimeError("empty typing test or key processing exception")


def server(preview=False):
    import tempfile
    os.makedirs(WORK, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=WORK, prefix="server-") as private:
        return server_run(private, preview)


def isolate_headers(core, src, scope):
    """Work on private copies for the server, preview and rolling upgrade tests."""
    if not re.fullmatch(r'AddyIME_Test_[a-f0-9]{32}', scope):
        raise ValueError("expected a unique test pipe name")
    shutil.copytree(core, src)
    def edit(name, *reps):
        with open(os.path.join(src, name), encoding="utf-8") as f: s = f.read()
        for a, b in reps:
            if s.count(a) != 1: sys.exit(f"{name} has changed: {a[:60]}")
            s = s.replace(a, b)
        with open(os.path.join(src, name), "w", encoding="utf-8", newline="") as f: f.write(s)
        return s
    edit("EngineProtocol.h", ("AddyIME_Engine_v1", scope), ("AddyIME_Engine_SingleInstance_v1", scope + "_Single"))
    edit("Settings.h", ("        wchar_t path[MAX_PATH] = {};\n        if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, path))) {", '        const wchar_t* path = _wgetenv(L"ADDY_DATA");\n        if (path) {'))
    s = edit("EngineServer.cpp"); a = s.index("    std::thread([hInstance]() {"); edit("EngineServer.cpp", (s[a:s.index("    }).detach();", a) + len("    }).detach();")], ""))  # disable update checks
    s = edit("EngineClient.h"); a = s.index("    std::wstring GetEngineExePath() const {")
    edit("EngineClient.h", (s[a:s.index("    bool TryLaunchEngine() {")], '    std::wstring GetEngineExePath() const { return L""; }\n\n'), ("    DictionaryEngine& Fallback() {\n", "    DictionaryEngine& Fallback() {\n        ++fallbackUsed;\n"),
         ("class EngineClient {\npublic:\n", "class EngineClient {\npublic:\n    int fallbackUsed = 0;\n"
          "    void forceLocalForTest() { Fallback(); }\n    bool hasLocalForTest() const { return bool(_fallback); }\n"))
    return edit


def server_run(private, preview=False):
    """a copy of the engine with another pipe name and its personal files in work, driven through EngineClient.h"""
    import uuid
    src, run, data = (os.path.join(private, x) for x in ("src", "run", "data"))
    os.makedirs(run, exist_ok=True); os.makedirs(data)
    edit = isolate_headers(os.path.join(ROOT, "src", "ime_core"), src, "AddyIME_Test_" + uuid.uuid4().hex)
    if preview:
        edit("TextService.h", ("\nprivate:\n", "\npublic:\n"))
        edit("Settings.h", ("bool useMsImeFallback = true;", "bool useMsImeFallback = false;"))
        jobs = [compiler(os.path.join(HERE, "preview138.cpp"), os.path.join(run, "preview138.exe"), src, "-lgdi32")]
    else:
        jobs = [compiler(os.path.join(src, "EngineServer.cpp"), os.path.join(run, "ServerTest.Engine.exe"), src, "-mwindows", "-static-libgcc", "-static-libstdc++", "-lgdi32", "-ladvapi32", "-lpsapi"),
                compiler(os.path.join(HERE, "servertest.cpp"), os.path.join(run, "servertest.exe"), src)]
    if any([j.wait() for j in jobs]): sys.exit("the compiler failed")
    for b in os.listdir(os.path.join(ROOT, "dict")):
        if b.endswith(".bin") and not os.path.exists(os.path.join(run, b)):
            try: os.link(os.path.join(ROOT, "dict", b), os.path.join(run, b))
            except OSError: shutil.copy(os.path.join(ROOT, "dict", b), run)
    env = dict(os.environ, ADDY_DATA=data)
    if preview:
        r = subprocess.run([os.path.join(run, "preview138.exe")], env=env, capture_output=True, encoding="utf-8", timeout=60)
        print(r.stdout)
        if r.stderr: print(r.stderr, file=sys.stderr)
        return r.returncode
    engine = subprocess.Popen([os.path.join(run, "ServerTest.Engine.exe")], env=env)
    try:
        r = subprocess.run([os.path.join(run, "servertest.exe")], env=env, capture_output=True, encoding="utf-8", timeout=180)
        print(r.stdout); print("the engine is", "still running" if engine.poll() is None else f"gone ({engine.returncode})")
    finally:
        engine.kill()
        engine.wait(timeout=15)
    local = subprocess.run([os.path.join(run, "servertest.exe"), "--fallback"], env=env,
                           capture_output=True, encoding="utf-8", timeout=60)
    print(local.stdout)
    return r.returncode or local.returncode


def main(argv):
    opts = {}
    for name in ("--sets", "--ms", "--tables", "--list", "--modes", "--jobs", "--every"):
        if name in argv: i = argv.index(name); opts[name] = argv[i + 1]; del argv[i:i + 2]
    cmd, args = argv[0] if argv else "", argv[1:]
    if cmd == "build" and len(args) in (0, 2): build(args)
    elif cmd == "prepare": prepare()
    elif cmd == "server": sys.exit(server())
    elif cmd == "preview": sys.exit(server(True))
    elif cmd in ("digits", "english", "slips", "learning", "scenarios", "forms", "keys") and args: getattr(Tests(args, opts), cmd)()
    else: sys.exit(__doc__)


if __name__ == "__main__":
    main(sys.argv[1:])
