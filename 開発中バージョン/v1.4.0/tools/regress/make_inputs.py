r"""Convert the legacy test sets in orig/ into the unified regress input format.

    python -I -X utf8 make_inputs.py <regress_dir>

Output in_<set>.tsv (UTF-8, LF):  romaji \t reading \t expected \t category \t prevCtx \t mode
  - the first four columns are the same as tools/sim/input*.tsv, so sim.cpp can read these files too
  - expected is empty for diff-only sets; mode = top (first candidate must match) | any (any candidate matches)
    | top0 (like top; the single-shot Convert runs without date/time candidates, as the old bench.cpp did)

Sources (copied into orig/ on 2026-12-10; they only existed in temporary folders of earlier sessions:
the first four in %TEMP%\claude\s\545337311991\scratchpad\harness, the pre.12 tests in
%USERPROFILE%\.gemini\antigravity\brain\915879b1-4c30-433e-8a2a-9d21bc89be65\scratch):
  set77        orig/regress.tsv                  77 collision-prone sentences (v1.2.0: 72/77 on ConvertJpSpanSmart)
  basic143     orig/corpus.txt                   143 short sentences / words (output diff only)
  long300      orig/corpus_long.txt              300 artificially concatenated long inputs (output diff only)
  trending263  orig/tr_in.txt                    263 new-word readings added in pre.13 (output diff only)
  pre12_real60    orig/audit_v120pre12.cpp          "実戦 60 文" (pre.12: 60/60 on Convert #1)
  pre12_regress67 orig/test_v120pre12.cpp           "リグレッション 67" (pre.12: 67/67)
  pre12_stress118 orig/stress_120_v120pre12.cpp     120-sentence stress test minus the 2 the original skipped
  pre12_round2_57 orig/stress_round2_v120pre12.cpp  60 unseen sentences minus the 3 the original skipped
"""
import os
import re
import sys

T = {}
T.update({
    "あ": "a", "い": "i", "う": "u", "え": "e", "お": "o",
    "か": "ka", "き": "ki", "く": "ku", "け": "ke", "こ": "ko", "が": "ga", "ぎ": "gi", "ぐ": "gu", "げ": "ge", "ご": "go",
    "さ": "sa", "し": "si", "す": "su", "せ": "se", "そ": "so", "ざ": "za", "じ": "zi", "ず": "zu", "ぜ": "ze", "ぞ": "zo",
    "た": "ta", "ち": "ti", "つ": "tu", "て": "te", "と": "to", "だ": "da", "ぢ": "di", "づ": "du", "で": "de", "ど": "do",
    "な": "na", "に": "ni", "ぬ": "nu", "ね": "ne", "の": "no",
    "は": "ha", "ひ": "hi", "ふ": "hu", "へ": "he", "ほ": "ho", "ば": "ba", "び": "bi", "ぶ": "bu", "べ": "be", "ぼ": "bo",
    "ぱ": "pa", "ぴ": "pi", "ぷ": "pu", "ぺ": "pe", "ぽ": "po",
    "ま": "ma", "み": "mi", "む": "mu", "め": "me", "も": "mo", "や": "ya", "ゆ": "yu", "よ": "yo",
    "ら": "ra", "り": "ri", "る": "ru", "れ": "re", "ろ": "ro", "わ": "wa", "を": "wo", "ゔ": "vu",
    "ぁ": "xa", "ぃ": "xi", "ぅ": "xu", "ぇ": "xe", "ぉ": "xo", "ゃ": "xya", "ゅ": "xyu", "ょ": "xyo", "ゎ": "xwa",
    "ー": "-", "、": ",", "。": ".", "！": "!", "？": "?", "・": "/", "「": "[", "」": "]",
})
for k, c in {"き": "ky", "ぎ": "gy", "し": "sy", "じ": "zy", "ち": "ty", "ぢ": "dy", "に": "ny", "ひ": "hy", "び": "by",
             "ぴ": "py", "み": "my", "り": "ry"}.items():
    for s, v in (("ゃ", "a"), ("ゅ", "u"), ("ょ", "o")):
        T[k + s] = c + v
for k, c in (("し", "sy"), ("じ", "zy"), ("ち", "ty")):
    T[k + "ぇ"] = c + "e"
T.update({"ふぁ": "fa", "ふぃ": "fi", "ふぇ": "fe", "ふぉ": "fo", "てぃ": "thi", "でぃ": "dhi", "とぅ": "twu", "どぅ": "dwu",
          "うぃ": "wi", "うぇ": "we", "うぉ": "who", "ゔぁ": "va", "ゔぃ": "vi", "ゔぇ": "ve", "ゔぉ": "vo", "いぇ": "ye",
          "つぁ": "tsa", "てゅ": "thu", "でゅ": "dhu", "ふゅ": "fyu", "くぁ": "qa"})
T.update({"し": "shi", "ち": "chi", "つ": "tsu", "ふ": "fu", "じ": "ji",
          "しゃ": "sha", "しゅ": "shu", "しょ": "sho", "ちゃ": "cha", "ちゅ": "chu", "ちょ": "cho",
          "じゃ": "ja", "じゅ": "ju", "じょ": "jo", "しぇ": "she", "ちぇ": "che", "じぇ": "je"})


def conv(s):
    """Same keystroke model as tools/sim/kana2romaji.py."""
    out, i = [], 0
    while i < len(s):
        if s[i] == "ん":
            nxt = s[i + 1] if i + 1 < len(s) else ""
            out.append("nn" if (nxt == "" or nxt in "あいうえおやゆよなにぬねのん" or nxt in "、。！？ー") else "n")
            i += 1
            continue
        if s[i] == "っ":
            j = i + 1
            r = T.get(s[j:j + 2]) or T.get(s[j:j + 1])
            if r and r[0] not in "aiueon-,.!?/[]x":
                out.append(r[0]); i += 1; continue
            out.append("xtu"); i += 1; continue
        if s[i:i + 2] in T:
            out.append(T[s[i:i + 2]]); i += 2; continue
        if s[i] in T:
            out.append(T[s[i]]); i += 1; continue
        out.append(s[i]); i += 1
    return "".join(out)


def read_lines(path):
    for line in open(path, encoding="utf-8-sig"):
        line = line.rstrip("\r\n")
        if line and not line.startswith("#"):
            yield line


def write(path, rows):
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        for raw, reading, exp, cat, prev, mode in rows:
            assert "\t" not in raw + reading + exp + cat + prev
            f.write("\t".join((raw, reading, exp, cat, prev, mode)) + "\n")
    print(f"{os.path.basename(path)}: {len(rows)} items")


def main():
    d = sys.argv[1]
    o = os.path.join(d, "orig")

    rows = []
    for line in read_lines(os.path.join(o, "regress.tsv")):
        r, e = line.split("\t")[:2]
        rows.append((conv(r), r, e, "set77", "", "top0"))
    write(os.path.join(d, "in_set77.tsv"), rows)

    for name, src in (("basic143", "corpus.txt"), ("long300", "corpus_long.txt"), ("trending263", "tr_in.txt")):
        rows = [(conv(r), r, "", name, "", "top0") for r in read_lines(os.path.join(o, src))]
        write(os.path.join(d, f"in_{name}.tsv"), rows)

    # { L"cat", L"reading", L"raw", L"prev", L"expected", false },
    src = open(os.path.join(o, "test_v120pre12.cpp"), encoding="utf-8").read()
    rows = []
    for m in re.finditer(r'\{\s*L"([^"]*)",\s*L"([^"]*)",\s*L"([^"]*)",\s*L"([^"]*)",\s*L"([^"]*)",\s*(true|false)\s*\}', src):
        cat, r, raw, prev, exp, anyc = m.groups()
        rows.append((raw, r, exp, cat, prev, "any" if anyc == "true" else "top"))
    write(os.path.join(d, "in_pre12_regress67.tsv"), rows)

    # { L"reading", L"expected" },   (+ the skip rules of each original harness)
    pair = re.compile(r'\{\s*L"([^"]*)",\s*L"([^"]*)"\s*\}')
    for name, fn, skips in (("pre12_real60", "audit_v120pre12.cpp", ()),
                            ("pre12_stress118", "stress_120_v120pre12.cpp", ("カット", "協力")),
                            ("pre12_round2_57", "stress_round2_v120pre12.cpp", ("向けて", "中", "にもん"))):
        src = open(os.path.join(o, fn), encoding="utf-8").read()
        rows = []
        for m in pair.finditer(src):
            r, exp = m.groups()
            if any(s in r for s in skips):
                continue
            rows.append((conv(r), r, exp, name, "", "top"))
        write(os.path.join(d, f"in_{name}.tsv"), rows)


if __name__ == "__main__":
    main()
