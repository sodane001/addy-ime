r"""Addy IME v1.2.10: words and names typed on their own, and names inside a sentence (simulator: clause.py build).

  python -I -X utf8 words.py run clausesim.exe v138 [--dict folder]   converts every list (MS-IME off) -> work\words_v138_<list>.tsv
  python -I -X utf8 words.py score v129 v1210 [--list 40]   how many are right; with --list what was fixed / broken

Lists (words\, reading <TAB> spelling ...; UTF-8, LF):
  dictionary.tsv  71,775 words of the word model whose reading has one clearly commonest spelling. Mostly rare words, so a table
                  that prefers everyday words loses a little here: a check against damage, not a measure of accuracy
  places.tsv      2,347 places, companies, stations ... and
  people.tsv      3,261 surnames, given names, historical people (reading, name, what an early v1.2.10 made of it, other names)
  everyday.tsv    128 words and short phrases that went wrong while v1.2.10 was made
  net.tsv         7,538 entries of the net dictionary (names, and names + a word: VTuber, YouTuber, games ...)
  netnames.tsv    2,000 names of the net dictionary, alone and in three sentences
Not every "broken" line is a mistake: SONY -> ソニー, the short name for the long one, 小豆 for AZKi typed あずき were wanted.
"""
import os, random, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
WORK = os.environ.get("ADDY_CLAUSE_WORK") or os.path.join(HERE, "work")
LISTS = ("dictionary", "places", "people", "everyday", "net", "netnames")
FRAMES = (("", ""), ("きのう", "のどうがをみた"), ("さいきん", "がにんきだ"), ("ともだちと", "のはなしをした"))


def rows(name):
    return [l.rstrip("\n").split("\t") for l in open(os.path.join(HERE, "words", name + ".tsv"), encoding="utf-8")]


def run(exe, tag, dictionary=None):
    os.makedirs(WORK, exist_ok=True)
    jobs = []
    for name in LISTS:
        source = os.path.join(WORK, f"words_{name}.in")
        with open(source, "w", encoding="utf-8", newline="\n") as f:
            for r in rows(name):
                for a, b in FRAMES if name == "netnames" else FRAMES[:1]: f.write(f"{a}{r[0]}{b}\tx\t\t\n")
        jobs.append(subprocess.Popen([exe if os.path.isabs(exe) else os.path.join(HERE, exe), dictionary or os.path.join(ROOT, "dict"), source,
                                      os.path.join(WORK, f"words_{tag}_{name}.tsv"), "0"], stdout=subprocess.DEVNULL))
    for j in jobs:
        if j.wait(): sys.exit("the simulator failed")


def score(base, tag, show):
    random.seed(1)
    for name in LISTS:
        want = rows(name)
        out = {t: [l.split("\t")[0] for l in open(os.path.join(WORK, f"words_{t}_{name}.tsv"), encoding="utf-8")] for t in (base, tag)}
        frames = FRAMES if name == "netnames" else FRAMES[:1]
        if any(len(v) != len(want)*len(frames) or any(not x.strip() for x in v) for v in out.values()):
            raise ValueError(f"missing output for {name}")
        for k, (a, b) in enumerate(frames):
            good = {t: [(r[1] in o) if name == "netnames" else r[1] == o for r, o in zip(want, out[t][k::len(frames)])] for t in (base, tag)}
            fixed = [i for i in range(len(want)) if good[tag][i] and not good[base][i]]
            broken = [i for i in range(len(want)) if good[base][i] and not good[tag][i]]
            print(f"{name + (' ' + a + '~' + b if a else ''):32} {len(want)}: {base} {sum(good[base])}, {tag} {sum(good[tag])}  (+{len(fixed)} / -{len(broken)})")
            if show:
                for label, idx in (("  fixed ", fixed), ("  broken", broken)):
                    pick = sorted(random.sample(idx, min(show, len(idx))))
                    print(label, "  ".join(f"{want[i][0]}: {out[base][i * len(frames) + k]}→{out[tag][i * len(frames) + k]}" for i in pick))


if __name__ == "__main__":
    a = sys.argv[1:]
    if len(a) == 3 and a[0] == "run": run(a[1], a[2])
    elif len(a) == 5 and a[0] == "run" and a[3] == "--dict": run(a[1], a[2], a[4])
    elif len(a) in (3, 5) and a[0] == "score": score(a[1], a[2], int(a[4]) if len(a) == 5 else 0)
    else: sys.exit(__doc__)
