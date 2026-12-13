# -*- coding: utf-8 -*-
import os
import re

base_dir = os.path.dirname(os.path.abspath(__file__))
base_jp_path = os.path.join(base_dir, "base_jp_dict.tsv")
base_en_path = os.path.join(base_dir, "base_en_dict.tsv")
google_en_path = os.path.join(base_dir, "google_20k.txt")
alpha_en_path = os.path.join(base_dir, "words_alpha.txt")

jp_out = os.path.join(base_dir, "system_dict.tsv")
en_out = os.path.join(base_dir, "english_dict.tsv")

reading_re = re.compile(r'^[\u3041-\u3096\u30A1-\u30F6\u30FC]+$')

seen_jp = set()
per_reading_count = {}
final_jp = []

# 0. Protect common everyday Hiragana words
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

# 1. Load Addy custom dictionary first (emojis, symbols, kaomoji, IT/AI)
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

# 2. Load SKK dictionaries in priority order with category tags
skk_sources = [
    ("SKK-JISYO.L", "", 6, 10),
    ("SKK-JISYO.geo", "地名", 4, 12),
    ("SKK-JISYO.station", "駅名", 4, 12),
    ("SKK-JISYO.propernoun", "固有名詞", 4, 12),
    ("SKK-JISYO.jinmei", "人名", 4, 12),
    ("SKK-JISYO.fullname", "人名", 4, 12),
]

for fname, cat, max_per_file, max_total_per_reading in skk_sources:
    fpath = os.path.join(base_dir, fname)
    if not os.path.exists(fpath):
        print(f"Missing {fname}, skipping")
        continue
    in_okuri_nasi = False
    added_count = 0
    with open(fpath, "r", encoding="euc_jp", errors="ignore") as f:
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
            if not reading_re.match(reading) or len(reading) > 22:
                continue

            rest = line[sp + 1:].strip()
            if not rest.startswith("/") or not rest.endswith("/"):
                continue

            raw_cands = rest[1:-1].split("/")
            added_for_reading = 0
            for rc in raw_cands:
                if not rc:
                    continue
                semi = rc.find(";")
                word = rc[:semi].strip() if semi >= 0 else rc.strip()
                if not word or word.startswith("(") or "\t" in word or "#" in word:
                    continue
                if len(word) > 36:
                    continue
                if (reading, word) in seen_jp:
                    continue
                if per_reading_count.get(reading, 0) >= max_total_per_reading:
                    break
                seen_jp.add((reading, word))
                final_jp.append((reading, word, cat))
                per_reading_count[reading] = per_reading_count.get(reading, 0) + 1
                added_count += 1
                added_for_reading += 1
                if added_for_reading >= max_per_file:
                    break
    print(f"Loaded {fname}: +{added_count} entries")

with open(jp_out, "w", encoding="utf-8", newline="\n") as f:
    f.write("# Addy IME v0.7.0 Mega System Dictionary (Addy + SKK L/geo/station/propernoun/jinmei/fullname)\n")
    for r, w, c in final_jp:
        if c:
            f.write(f"{r}\t{w}\t{c}\n")
        else:
            f.write(f"{r}\t{w}\n")

# 3. Merge English dictionaries (Base + Google 20k + dwyl words_alpha 370k)
en_re = re.compile(r'^[a-z]{3,28}$')
en_re_short = re.compile(r'^[a-z]{2,28}$')
en_set = set()

# Keep 2-letter words from base & google_20k, and 3+ letter words from words_alpha
for p in (base_en_path, google_en_path):
    if os.path.exists(p):
        with open(p, "r", encoding="utf-8", errors="ignore") as f:
            for line in f:
                w = line.strip().lower()
                if w and not w.startswith("#") and en_re_short.match(w):
                    en_set.add(w)

if os.path.exists(alpha_en_path):
    with open(alpha_en_path, "r", encoding="utf-8", errors="ignore") as f:
        for line in f:
            w = line.strip().lower()
            if w and en_re.match(w):
                en_set.add(w)

en_sorted = sorted(en_set)
with open(en_out, "w", encoding="utf-8", newline="\n") as f:
    f.write("# Addy IME v0.7.0 Mega English Dictionary (Base + Google 20k + dwyl words_alpha)\n")
    for w in en_sorted:
        f.write(w + "\n")

print(f"FINAL Japanese system_dict.tsv: {len(final_jp)} entries")
print(f"FINAL English english_dict.tsv: {len(en_sorted)} words")
print(f"GRAND TOTAL: {len(final_jp) + len(en_sorted)} entries!")
