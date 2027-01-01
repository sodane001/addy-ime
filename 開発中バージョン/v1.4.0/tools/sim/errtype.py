"""Addy IME v1.2.6: classify failures by error TYPE and print counts only (safe for confirm-only sets).
usage: python -I -X utf8 errtype.py <input.tsv> <sim_out.tsv> [holdout_cats] [--dev-only] [--examples N]
Types (one per differing fragment; a sentence counts once per type it has):
  num       digits or kanji numerals differ
  kanakan   one side kana only, the other has kanji (notation: きれい / 綺麗, 片付け / 片づけ ...)
  hirakata  both kana, hiragana vs katakana
  homo      both sides have kanji, same length (homophone swap: 洗濯 / 選択)
  seg       both sides have kanji, different length (boundary / word-choice error)
  punct     punctuation / symbols only
  other
--examples prints N examples per type (never use this on confirm-only sets).
"""
import sys, os, difflib, collections, re
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from score import norm

KAN = re.compile(r"[一-鿿々〆]")
HIRA = re.compile(r"^[ぁ-ゖー]*$")
KATA = re.compile(r"^[ァ-ヺー]*$")
NUM = re.compile(r"[0-9０-９〇一二三四五六七八九十百千万億兆]")
PUN = re.compile(r"^[、。，．,.!?！？「」『』（）()・…ー〜~\s]*$")


def kind(a, b):
    if a == b:
        return None
    if PUN.match(a) and PUN.match(b):
        return "punct"
    na, nb = NUM.findall(a), NUM.findall(b)
    if (re.search(r"[0-9０-９]", a + b)) or (na != nb and (na or nb) and not (KAN.search(a.replace("".join(na), "")) and KAN.search(b.replace("".join(nb), "")))):
        if na != nb:
            return "num"
    ka, kb = bool(KAN.search(a)), bool(KAN.search(b))
    if ka != kb:
        return "kanakan"
    if not ka and not kb:
        if (HIRA.match(a) and KATA.match(b)) or (KATA.match(a) and HIRA.match(b)) or not (a and b):
            return "hirakata" if a and b else "other"
        return "other"
    return "homo" if len(a) == len(b) else "seg"


def frags(a, b):
    sm = difflib.SequenceMatcher(None, a, b, autojunk=False)
    out = []
    ops = [o for o in sm.get_opcodes() if o[0] != "equal"]
    for op, i1, i2, j1, j2 in ops:
        # widen to whole runs of the same script so 洗濯 / 選択 is compared as words
        def widen(s, i, j):
            while i > 0 and j - i < 12 and (KAN.match(s[i - 1]) and (i >= len(s) or KAN.match(s[min(i, len(s) - 1)]) or i == j)):
                i -= 1
            while j < len(s) and j - i < 12 and KAN.match(s[j]) and (j == 0 or KAN.match(s[j - 1]) or i == j):
                j += 1
            return i, j
        i1, i2 = widen(a, i1, i2)
        j1, j2 = widen(b, j1, j2)
        out.append((a[i1:i2], b[j1:j2]))
    return out


def main():
    args = [x for x in sys.argv[1:] if not x.startswith("--")]
    src, simout = args[:2]
    holdout = set(args[2].split(",")) if len(args) > 2 else set()
    nex = int(sys.argv[sys.argv.index("--examples") + 1]) if "--examples" in sys.argv else 0
    if nex:
        args = [x for x in args if x != str(nex)]
    cats = [l.rstrip("\n").split("\t")[3] for l in open(src, encoding="utf-8") if l.strip()]
    rows = [l.rstrip("\n").split("\t") for l in open(simout, encoding="utf-8") if l.strip()]
    sent = collections.Counter()
    nfail = n = 0
    ex = collections.defaultdict(list)
    for cat, r in zip(cats, rows):
        if cat in holdout:
            continue
        n += 1
        alts = [norm(e) for e in r[2].split(" || ")]
        g = norm(r[3])
        if g in alts:
            continue
        nfail += 1
        best = max(alts, key=lambda a: difflib.SequenceMatcher(None, a, g, autojunk=False).ratio())
        ks = set()
        for a, b in frags(best, g):
            k = kind(a, b)
            if k:
                ks.add(k)
                if nex and len(ex[k]) < nex:
                    ex[k].append(f"{a}→{b}  | {r[2]} | {r[3]}")
        for k in ks:
            sent[k] += 1
    line = f"n={n} fail={nfail}  " + "  ".join(f"{k} {sent[k]}" for k in ["homo", "seg", "kanakan", "hirakata", "num", "punct", "other"])
    print(line)
    for k, v in ex.items():
        print(f"== {k}")
        for e in v:
            print("  " + e)


if __name__ == "__main__":
    main()
