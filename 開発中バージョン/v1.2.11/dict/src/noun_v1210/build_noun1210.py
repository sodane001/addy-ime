"""Addy IME v1.2.10 (topic1210): compile the table of nouns of one reading (HomoNoun.h).
usage: python -I -X utf8 build_noun1210.py <out dir holding ime_core files> [--old=topic_v128.tsv,topic_v129.tsv] [--stat=addy_stat.bin]
       (the shipped tables: --old=<dict\\src>\\topic_v128.tsv,<dict\\src>\\topic_v129.tsv)
       (reads scenes.txt, n1.txt, n2.txt ... next to this script) -> HomoNounData.inc, HomoNounScene.inc

n*.txt: blocks separated by an empty line. First line: the reading (Hiragana). Then one line per spelling:
    <spelling><base 0-5><marks> <TAB> clue clue ...
  base  : how common the spelling is in everyday sentences, in points (2 = it replaces an unsupported spelling of base 0)
  marks : a = only a na-adjective (never が / を / は / も / から), k = listed only so that it can give way (a verb form),
          n = not a noun of する whatever the model says, w = never part of a compound,
          j = no word at all (夜な気): the base alone may replace it
  clues : see HomoNoun.h: word, ^word (half), !word (against), =text (right after), <text (right before), >text (the next
          clause starts with it), ~word (only in the clause next to it), @scene (every word of the scene, half each)
A reading may appear in several files: its rows are merged (the last base wins).
--old: the rows of the v1.2.8 / v1.2.9 topic tables for the same readings are added as evidence (word = word, ~word = near,
^word = half, @scene = scene).
"""
import os, re, struct, sys

HERE = os.path.dirname(os.path.abspath(__file__))
HIRA = re.compile(r"^[ぁ-ゖー]+$")
ENTRY = re.compile(r"^(.+?)([0-9])?([aknwj]*)$")

# na-adjectives that are never a noun before が / を / は / も / から (深刻 against 申告が)
NA_ONLY = set("""深刻 快調 不要 適正 正確 慎重 精巧 高価 性急 懸命 賢明 軽快 爽快 閑静 優良 高尚 容易 急速 寡黙 強大 高貴 厳格 貴重 神聖
丁重 低調 堅調 軽微 過敏 心外 整然 不適 妥当 過激 悲惨 凄惨 華麗 簡潔 強硬 勇敢 冷静 奇怪 過大 不当 強力 巨大 高等""".split())


# Bare particles say little about a noun: '=が' counts a quarter. '*=が' in the table = the full weight after all.
BARE = set("""= の が を に で は も から と や へ より まで だ です でし な し する して した しま され でき 、 には では""".split())
BARE_PREV = set("い な た る の う く て が を に で と は も へ や".split())
FORMS = {"=があ": "=がある =があり =があっ =があれ =があろ", "=がな": "=がない =がなく =がなか =がなけ =がなさ",
         "=にな": "=になる =になり =になっ =になれ =になら", "=とな": "=となる =となり =となっ =となれ =となら",
         "=もな": "=もない =もなく =もなか", "=もあ": "=もある =もあり =もあっ", "=がい": "=がいい", "=でな": "=でない =でなく",
         "=のい": "=のいい", "=がよ": "=がよい =がよく =がよか =がよけ =がよさ", "=のよ": "=のよい =のよさ"}


def norm_clue(c):
    """the table's shorthand -> the clues of HomoNoun.h"""
    neg = c.startswith("!")
    b = c.lstrip("!")
    full = b.startswith("*")
    b = b.lstrip("*")
    half = b.startswith("^")
    b = b.lstrip("^")
    if b in FORMS:
        l = FORMS[b].split()
    else:
        l = [b]
    out = []
    for x in l:
        w = "^" if half else ""
        if not full and not half and x[0] == "=" and x[1:] in BARE:
            w = "."
        if not full and not half and x[0] == "<" and x[1:] in BARE_PREV:
            w = "^"
        out.append(("!" if neg else "") + w + x)
    return out


def esc(s):
    return s.replace("\\", "\\\\").replace('"', '\\"')


def load_groups(stat):
    sys.path.insert(0, os.path.join(os.path.dirname(HERE), "usage_v1210"))
    import importlib.util
    spec = importlib.util.spec_from_file_location("statbin", os.path.join(os.path.dirname(HERE), "usage_v1210", "statbin.py"))
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    d = m.load(stat) if stat else m.load()
    return d


def main():
    outdir = sys.argv[1]
    old, stat = [], None
    only = None
    for a in sys.argv[2:]:
        if a.startswith("--old="):
            old = a[6:].split(",")
        elif a.startswith("--stat="):
            stat = a[7:]
        elif a.startswith("--only="):
            only = set(a[7:].split(","))
    d = load_groups(stat)
    errors = 0
    # scenes
    scenes, order_s = {}, []
    def add_scene(name, words):
        if name not in scenes:
            scenes[name] = []
            order_s.append(name)
        for w in words:
            if w not in scenes[name]:
                scenes[name].append(w)
    def read_scenes(path, only_known=False):
        for line in open(path, encoding="utf-8-sig"):
            line = line.rstrip("\r\n")
            if line.startswith("@") and "\t" in line:
                name, words = line.split("\t", 1)
                name = name[1:].strip()
                if only_known and name not in scenes and name not in used_old:
                    continue
                add_scene(name, words.split())
    read_scenes(os.path.join(HERE, "scenes.txt"))
    # rows
    groups, order = {}, []  # reading -> {spelling: [base, marks, clues]}
    files = sorted(f for f in os.listdir(HERE) if re.match(r"^n\d+\.txt$", f))
    if only:
        files = [f for f in files if f in only]
    for fn in files:
        reading = None
        for no, line in enumerate(open(os.path.join(HERE, fn), encoding="utf-8-sig"), 1):
            line = line.rstrip("\r\n")
            if line.startswith("#"):
                continue
            if not line.strip():
                reading = None
                continue
            if reading is None:
                reading = line.strip()
                if not HIRA.match(reading):
                    print(f"{fn}:{no}: reading expected: {line}")
                    errors += 1
                if reading not in groups:
                    groups[reading] = {}
                    order.append(reading)
                continue
            cols = line.split("\t")
            m = ENTRY.match(cols[0].strip())
            sp, base, marks = m.group(1), m.group(2), m.group(3)
            clues = [y for x in (cols[1].split() if len(cols) > 1 else []) for y in norm_clue(x)]
            for c in clues:
                if "|" in c or c in ("=", "<", ">", "~", "^", "!", "@"):
                    print(f"{fn}:{no}: bad clue {c!r}: {line}")
                    errors += 1
                b = c.lstrip("!^.")
                if b.startswith("@") and b[1:] not in scenes:
                    if b[1:] == "nursery":
                        continue
                    print(f"{fn}:{no}: unknown scene {c}")
                    errors += 1
            g = groups[reading]
            if sp in g:
                e = g[sp]
                if base is not None:
                    e[0] = int(base)
                e[1] = "".join(sorted(set(e[1]) | set(marks)))
                e[2] += [c for c in clues if c not in e[2]]
            else:
                g[sp] = [int(base or 0), marks, list(dict.fromkeys(clues))]
    # the older topic tables: more evidence for the same readings
    used_old = set()
    nold = 0
    for path in old:
        for line in open(path, encoding="utf-8-sig"):
            line = line.rstrip("\r\n")
            if line.startswith("@") and "\t" in line:
                used_old.add(line.split("\t", 1)[0][1:].strip())
    for path in old:
        read_scenes(path, only_known=True)
    for path in old:
        for line in open(path, encoding="utf-8-sig"):
            line = line.rstrip("\r\n")
            if not line.strip() or line.lstrip().startswith("#") or line.startswith("@"):
                continue
            cols = line.split("\t")
            if len(cols) < 3 or cols[0].strip() not in groups:
                continue
            reading, sp = cols[0].strip(), cols[1].strip()
            fl = cols[3].strip() if len(cols) > 3 else ""
            if "s" in fl:
                continue
            g = groups[reading]
            e = g.setdefault(sp, [0, "", []])
            bare = {c.lstrip("!^.") for c in e[2]}
            for w in cols[2].split():
                b = w.lstrip("^~")
                if b in bare or b == sp or b in g:
                    continue
                if w.startswith("@"):
                    if w not in e[2]:
                        e[2].append(w)
                        nold += 1
                    continue
                e[2].append(w)
                nold += 1
    # ご / お as a clue = right before the word
    for r in order:
        for e in groups[r].values():
            e[2] = ['<' + c if c in ('ご', 'お') else c for c in e[2]]
    if errors:
        print(errors, "error(s); nothing written")
        sys.exit(1)
    # out
    sid = {n: i + 1 for i, n in enumerate(order_s)}
    with open(os.path.join(outdir, "HomoNounScene.inc"), "w", encoding="utf-8", newline="\n") as f:
        f.write("// Generated by build_noun1210.py from scenes.txt. Do not edit.\n")
        for n in order_s:
            f.write('L"%s", // %d @%s\n' % (esc("|".join(scenes[n])), sid[n], n))
    lines, nsp, ncl, dropped = [], 0, 0, 0
    for r in order:
        g = groups[r]
        # (a reading with one spelling stands in the way of the shorter readings: 自転車 is not 時点|車)
        for sp, (base, marks, clues) in g.items():
            grp = {t[4] for t in d.get(r, []) if t[0] == sp}
            cost = min([t[3] for t in d.get(r, []) if t[0] == sp and t[4] in (9, 21, 22, 23, 25, 3, 6)], default=9990) // 10
            if not clues and base == 0 and cost >= 999 and "j" not in marks:
                dropped += 1
                continue
            flags = 0
            if 22 in grp:
                flags |= 1
            if any(c.lstrip("!^.") == "=する" for c in clues):
                flags |= 1
            if 23 in grp:
                flags |= 2
            if sp in NA_ONLY or "a" in marks:
                flags |= 2 | 4
            if "k" in marks:
                flags |= 8
            if "n" in marks:
                flags &= ~1
            if "w" in marks:
                flags |= 16
            if "j" in marks:
                flags |= 32
            out = []
            for c in clues:
                i = 0
                while i < len(c) and c[i] in "!^.":
                    i += 1
                if c[i] == "@":
                    out.append(c[:i] + "@%d" % sid[c[i + 1:]])
                else:
                    out.append(c)
            lines.append('{ L"%s", L"%s", %d, %d, %d, L"%s" },\n' % (esc(r), esc(sp), base, flags, min(cost, 999), esc("|".join(out))))
            nsp += 1
            ncl += len(out)
    with open(os.path.join(outdir, "HomoNounData.inc"), "w", encoding="utf-8", newline="\n") as f:
        f.write("// Generated by build_noun1210.py from " + ", ".join(files) + ". Do not edit.\n")
        f.writelines(lines)
    print(f"{len(order)} readings, {nsp} spellings, {ncl} clues ({nold} from the older tables), {len(order_s)} scenes; {dropped} spellings dropped")


main()
