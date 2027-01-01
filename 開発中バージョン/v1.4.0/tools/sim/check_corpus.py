"""Addy IME v1.2.3: 手書きコーパス（reading<TAB>expected）の書式と読みの整合を調べる。
usage: python -I -X utf8 check_corpus.py <file.tsv> [--dups]
  - 読みは ひらがな・ー・、！？ だけ
  - 期待文（' || ' 区切りの別解それぞれ）のかな部分が、読みの中に同じ順序で現れること
    （漢字・数字・英字のかたまりは 1 文字以上の任意の読みに対応させる）
  - --dups を付けると、既存コーパス input*.tsv と同じ読みの行も報告する
終了コード: 0 = 問題なし、1 = 問題あり
"""
import os, re, sys

HIRA = "ぁ-ゖ"
READ_OK = re.compile(rf"^[{HIRA}ー、！？]+$")


def kata2hira(s):
    return "".join(chr(ord(c) - 0x60) if "ァ" <= c <= "ヶ" else c for c in s)


def to_regex(exp):
    exp = kata2hira(exp)
    out, i, n = [], 0, len(exp)
    while i < n:
        c = exp[i]
        if re.match(rf"[{HIRA}ー、！？]", c):
            out.append(re.escape(c)); i += 1
        else:
            while i < n and not re.match(rf"[{HIRA}ー、！？]", exp[i]):
                i += 1
            out.append(".+")
    return re.compile("^" + "".join(out) + "$")


def main():
    path = sys.argv[1]
    dups = "--dups" in sys.argv
    known = set()
    if dups:
        here = os.path.dirname(os.path.abspath(__file__))
        for name in os.listdir(here):
            if re.fullmatch(r"input\d*\.tsv", name):
                for l in open(os.path.join(here, name), encoding="utf-8"):
                    p = l.rstrip("\n").split("\t")
                    if len(p) >= 2:
                        known.add(p[1])
    bad = 0; n = 0; seen = {}; cats = {}; cat = "(none)"
    for ln, line in enumerate(open(path, encoding="utf-8-sig"), 1):
        line = line.rstrip("\r\n")
        if line.startswith("#="):
            cat = line[2:].strip(); continue
        if not line or line.startswith("#"):
            continue
        p = line.split("\t")
        if len(p) != 2:
            print(f"{ln}: 列数が 2 ではない: {line}"); bad += 1; continue
        r, e = p
        n += 1; cats[cat] = cats.get(cat, 0) + 1
        if not READ_OK.match(r):
            print(f"{ln}: 読みにひらがな以外: {r}"); bad += 1
        if r in seen:
            print(f"{ln}: 読みが {seen[r]} 行目と重複: {r}"); bad += 1
        seen.setdefault(r, ln)
        if dups and r in known:
            print(f"{ln}: 既存コーパスと同じ読み: {r}"); bad += 1
        for alt in e.split(" || "):
            if not alt.strip() or alt != alt.strip():
                print(f"{ln}: 別解の前後に空白または空: {e}"); bad += 1; continue
            if "。" in alt or " " in alt or "　" in alt:
                print(f"{ln}: 句点または空白を含む: {alt}"); bad += 1
            if not to_regex(alt).match(r):
                print(f"{ln}: 読みと期待文が合わない: {r} / {alt}"); bad += 1
    print(f"lines={n} problems={bad} " + " ".join(f"{k}:{v}" for k, v in cats.items()))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
