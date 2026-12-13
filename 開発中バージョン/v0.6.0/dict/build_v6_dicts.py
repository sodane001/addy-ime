# -*- coding: utf-8 -*-
import os
import re

base_dir = os.path.dirname(os.path.abspath(__file__))
base_jp_path = os.path.join(base_dir, "base_jp_dict.tsv")
skk_path = os.path.join(base_dir, "SKK-JISYO.L")
base_en_path = os.path.join(base_dir, "base_en_dict.tsv")
google_en_path = os.path.join(base_dir, "google_20k.txt")

jp_out = os.path.join(base_dir, "system_dict.tsv")
en_out = os.path.join(base_dir, "english_dict.tsv")

# Valid Japanese reading: hiragana, katakana, prolonged sound mark
reading_re = re.compile(r'^[\u3041-\u3096\u30A1-\u30F6\u30FC]+$')

seen_jp = set()
per_reading_count = {}
final_jp = []

# 0. Protect common everyday Hiragana words from being overridden by obscure SKK-JISYO.L kanji (e.g. いい->飯, です->死)
protected_basics = [
    ("いい", "いい"), ("いい", "良い"), ("よい", "良い"), ("です", "です"), ("ます", "ます"),
    ("した", "した"), ("ない", "ない"), ("ある", "ある"), ("いる", "いる"), ("する", "する"),
    ("なる", "なる"), ("こと", "こと"), ("こと", "事"), ("もの", "もの"), ("もの", "物"),
    ("ため", "ため"), ("ため", "為"), ("よう", "よう"), ("これ", "これ"), ("それ", "それ"),
    ("あれ", "あれ"), ("どれ", "どれ"), ("ここ", "ここ"), ("そこ", "そこ"), ("どこ", "どこ"),
    ("いつ", "いつ"), ("だれ", "誰"), ("なに", "何"), ("なん", "何"), ("から", "から"),
    ("まで", "まで"), ("より", "より"), ("ので", "ので"), ("のに", "のに"), ("けど", "けど"),
    ("でも", "でも"), ("だけ", "だけ"), ("ほど", "ほど"), ("など", "など"), ("くらい", "くらい"),
    ("ぐらい", "ぐらい"), ("とても", "とても"), ("すごく", "すごく"), ("ちょっと", "ちょっと"),
    ("やっぱり", "やっぱり"), ("やはり", "やはり"), ("ちゃんと", "ちゃんと"), ("しっかり", "しっかり"),
    ("もう", "もう"), ("まだ", "まだ"), ("また", "また"), ("すぐ", "すぐ"), ("いま", "今"),
]
for r, w in protected_basics:
    if (r, w) not in seen_jp:
        seen_jp.add((r, w))
        final_jp.append((r, w, ""))
        per_reading_count[r] = per_reading_count.get(r, 0) + 1

# 1. Load Addy custom dictionary first (highest priority: emojis, symbols, kaomoji, modern IT/AI)
with open(base_jp_path, "r", encoding="utf-8") as f:
    for line in f:
        line = line.rstrip("\r\n")
        if not line or line.startswith("#"):
            continue
        cols = line.split("\t")
        if len(cols) >= 2:
            r = cols[0].strip()
            w = cols[1].strip()
            c = cols[2].strip() if len(cols) >= 3 else ""
            if r and w and (r, w) not in seen_jp:
                seen_jp.add((r, w))
                final_jp.append((r, w, c))
                per_reading_count[r] = per_reading_count.get(r, 0) + 1

# 2. Parse SKK-JISYO.L (okuri-nasi entries)
in_okuri_nasi = False
skk_added = 0
with open(skk_path, "r", encoding="euc_jp", errors="ignore") as f:
    for line in f:
        line = line.rstrip("\r\n")
        if line.startswith(";; okuri-nasi entries."):
            in_okuri_nasi = True
            continue
        if not in_okuri_nasi or not line or line.startswith(";"):
            continue

        sp = line.find(" ")
        if sp <= 0:
            continue
        reading = line[:sp].strip()
        if not reading_re.match(reading) or len(reading) > 20:
            continue

        rest = line[sp + 1:].strip()
        if not rest.startswith("/") or not rest.endswith("/"):
            continue

        raw_cands = rest[1:-1].split("/")
        added_for_reading = 0
        for rc in raw_cands:
            if not rc:
                continue
            # Strip SKK annotation after ';'
            semi = rc.find(";")
            word = rc[:semi].strip() if semi >= 0 else rc.strip()
            if not word or word.startswith("(") or "\t" in word or "#" in word:
                continue
            if len(word) > 32:
                continue
            if (reading, word) in seen_jp:
                continue
            if per_reading_count.get(reading, 0) >= 8:
                break
            seen_jp.add((reading, word))
            final_jp.append((reading, word, ""))
            per_reading_count[reading] = per_reading_count.get(reading, 0) + 1
            skk_added += 1
            added_for_reading += 1
            if added_for_reading >= 6:
                break

with open(jp_out, "w", encoding="utf-8", newline="\n") as f:
    f.write("# Addy IME v0.6.0 System Dictionary (Addy Custom + SKK-JISYO.L okuri-nasi)\n")
    for r, w, c in final_jp:
        if c:
            f.write(f"{r}\t{w}\t{c}\n")
        else:
            f.write(f"{r}\t{w}\n")

# 3. Merge English dictionaries
en_re = re.compile(r'^[a-z]{2,30}$')
en_set = set()
for p in (base_en_path, google_en_path):
    with open(p, "r", encoding="utf-8", errors="ignore") as f:
        for line in f:
            w = line.strip().lower()
            if w and not w.startswith("#") and en_re.match(w):
                en_set.add(w)

en_sorted = sorted(en_set)
with open(en_out, "w", encoding="utf-8", newline="\n") as f:
    f.write("# Addy IME v0.6.0 English Dictionary (Base + Google 20k)\n")
    for w in en_sorted:
        f.write(w + "\n")

print(f"Japanese system_dict.tsv: {len(final_jp)} entries (SKK added: {skk_added})")
print(f"English english_dict.tsv: {len(en_sorted)} words")
print(f"GRAND TOTAL: {len(final_jp) + len(en_sorted)} entries!")
