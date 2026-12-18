"""Addy IME v1.2.8 (topic128): compile the topic table (homophones told apart by the topic of the sentence).
usage: python -I -X utf8 build_topic.py <out dir holding ime_core files> <topic tsv> [<topic tsv> ...]
       -> writes <out dir>\\TopicData.inc (included by TopicTable.h) and prints a summary

TSV: one line per spelling (UTF-8, '#' starts a comment)
  reading <TAB> spelling <TAB> topic words separated by spaces <TAB> flags (optional)
  - reading : Hiragana; every reading needs two spellings or more
  - spelling: the written word (a verb / adjective: the part before its conjugation, 送 / 贈 for おく)
  - topics  : words commonly used together with this spelling; '~word' only keeps this spelling, it never makes
              the engine switch to it (for generic words: 月 for 期間); '^word' counts half (two of them make one:
              お店 + 予約 for 幹事)
  - flags   : 'p' = the word must be followed by a particle or by a Kanji / Katakana word (いっかい|の, not いっかい|行った);
              'P' = by a particle only (one-Kanji words: せき|が, not 席|替え);
              's' = a verb / adjective stem (送 / 贈): only at the start of the clause, followed by its Hiragana ending;
              a digit = how many different topic words are needed to switch to this spelling (default 1)
"""
import os, re, sys

HIRA = re.compile(r"^[ぁ-ゖー]+$")


def esc(s):
    return s.replace("\\", "\\\\").replace('"', '\\"')


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        sys.exit(2)
    outdir = sys.argv[1]
    outname = "TopicData.inc"
    args = sys.argv[2:]
    if args and args[0].startswith("--out="):
        outname = args[0][6:]
        args = args[1:]
    sys.argv = sys.argv[:2] + args
    groups = {}  # reading -> {spelling: (strong, weak, need, flags)}
    order = []
    errors = 0
    # v1.2.9 (nctx129): scenes. A line "@name<TAB>words" defines a bag of words of one scene (office, school, hospital);
    # '@name' among the topic words of a spelling stands for every word of that bag, each counting half ('^'): two
    # words of the scene make one topic word, and one of them already keeps the spelling.
    scenes = {}
    for path in sys.argv[2:]:
        for line in open(path, encoding="utf-8-sig"):
            line = line.rstrip("\r\n")
            if line.startswith("@") and "\t" in line:
                name, words = line.split("\t", 1)
                scenes.setdefault(name[1:].strip(), []).extend(w for w in words.split() if w not in scenes.get(name[1:].strip(), []))
    for path in sys.argv[2:]:
        for no, line in enumerate(open(path, encoding="utf-8-sig"), 1):
            line = line.rstrip("\r\n")
            if not line.strip() or line.lstrip().startswith("#") or line.startswith("@"):
                continue
            cols = line.split("\t")
            if len(cols) < 3:
                print(f"{path}:{no}: needs reading, spelling and topics: {line}")
                errors += 1
                continue
            reading, spelling, topics = cols[0].strip(), cols[1].strip(), cols[2].split()
            exp = []
            for w in topics:
                if w.startswith("@"):
                    if w[1:] not in scenes:
                        print(f"{path}:{no}: unknown scene {w}")
                        errors += 1
                        continue
                    exp += ["^" + x for x in scenes[w[1:]] if x not in topics and x != spelling]
                else:
                    exp.append(w)
            topics = exp
            flags = cols[3].strip() if len(cols) > 3 else ""
            if not HIRA.match(reading):
                print(f"{path}:{no}: the reading must be Hiragana: {reading}")
                errors += 1
                continue
            need = 1
            fl = 0
            for ch in flags:
                if ch.isdigit():
                    need = int(ch)
                elif ch == "p":
                    fl |= 1
                elif ch == "P":
                    fl |= 2
                elif ch == "s":
                    fl |= 4
                elif ch == "v":  # v1.2.9: a noun of する (協議 / 冠水): 協議|した is still the noun
                    fl |= 8
                else:
                    print(f"{path}:{no}: unknown flag {ch}")
                    errors += 1
            strong = [w for w in topics if not w.startswith(("~", "^"))]
            weak = [w[1:] for w in topics if w.startswith("~") and len(w) > 1]
            half = [w[1:] for w in topics if w.startswith("^") and len(w) > 1]
            g = groups.setdefault(reading, {})
            if reading not in order:
                order.append(reading)
            if spelling in g:
                s0, w0, h0, n0, f0 = g[spelling]
                strong = s0 + [w for w in strong if w not in s0]
                weak = w0 + [w for w in weak if w not in w0]
                half = h0 + [w for w in half if w not in h0]
                need, fl = max(need, n0), fl | f0
            g[spelling] = (strong, weak, half, need, fl)
    lines = []
    nsp = nwords = 0
    for reading in order:
        g = groups[reading]
        if len(g) < 2:
            print(f"warning: {reading} has only one spelling ({', '.join(g)}), skipped")
            continue
        for spelling, (strong, weak, half, need, fl) in g.items():
            for w in strong + weak + half:
                for other in g:
                    if w == other:
                        print(f"warning: {reading}/{spelling}: topic word {w} is a spelling of the same reading")
            spell = set(g)
            half = [w for w in half if w not in spell and w not in strong and w not in weak]
            words = strong + ["~" + w for w in weak] + ["^" + w for w in half]
            lines.append('{ L"%s", L"%s", L"%s", %d, %d },\n' % (esc(reading), esc(spelling), esc("|".join(words)), need, fl))
            nsp += 1
            nwords += len(words)
    if errors:
        print(f"{errors} error(s); nothing written")
        sys.exit(1)
    out = os.path.join(outdir, outname)
    with open(out, "w", encoding="utf-8", newline="\n") as f:
        f.write("// Generated by build_topic.py from " + ", ".join(os.path.basename(p) for p in sys.argv[2:]) + ". Do not edit.\n")
        f.writelines(lines)
    print(f"{out}: {len(order)} readings, {nsp} spellings, {nwords} topic words")


main()
