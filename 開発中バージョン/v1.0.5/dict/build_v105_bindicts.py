# -*- coding: utf-8 -*-
import os
import struct
import time

t0 = time.time()
v8_dict = r"d:\自作ソフト\Addy IME\開発中バージョン\v0.8.0\dict"
v102_extra = r"d:\自作ソフト\Addy IME\開発中バージョン\v1.0.2\dict\extra_sources"
v103_extra = r"d:\自作ソフト\Addy IME\開発中バージョン\v1.0.3\dict\extra_sources"
v105_dict = r"d:\自作ソフト\Addy IME\開発中バージョン\v1.0.5\dict"
os.makedirs(v105_dict, exist_ok=True)

jp_bin_out = os.path.join(v105_dict, "addy_dict.bin")
en_bin_out = os.path.join(v105_dict, "addy_en.bin")

dict_map = {}

def add_entry(reading, surface, ann, score):
    if not reading or not surface or len(reading) > 32 or len(surface) > 48:
        return
    lst = dict_map.get(reading)
    if lst is None:
        dict_map[reading] = [(score, surface, ann)]
    else:
        for idx, (sc, sf, an) in enumerate(lst):
            if sf == surface:
                if score < sc or (not an and ann):
                    lst[idx] = (min(sc, score), sf, an if an else ann)
                return
        lst.append((score, surface, ann))

print("[1/5] Loading base system_dict.tsv + Mozc dictionary00..09...")
with open(os.path.join(v8_dict, "system_dict.tsv"), "r", encoding="utf-8") as f:
    for line_no, line in enumerate(f):
        line = line.rstrip("\r\n")
        if not line or line.startswith("#"):
            continue
        cols = line.split("\t")
        if len(cols) >= 2:
            r, w = cols[0], cols[1]
            c = cols[2] if len(cols) >= 3 else ""
            score = -100000 + line_no if line_no < 2800 else 50000 + (line_no % 10000)
            add_entry(r, w, c, score)

mozc_dir = os.path.join(v8_dict, "mozc")
sahen_candidates = []
for i in range(10):
    p = os.path.join(mozc_dir, f"dictionary0{i}.txt")
    if not os.path.exists(p):
        continue
    with open(p, "r", encoding="utf-8", errors="ignore") as f:
        for line in f:
            line = line.rstrip("\r\n")
            if not line:
                continue
            cols = line.split("\t")
            if len(cols) >= 5:
                r = cols[0]
                try:
                    cost = int(cols[3])
                except ValueError:
                    cost = 8000
                w = cols[4]
                if r and w:
                    add_entry(r, w, "", cost)
                    if cost < 7000 and 2 <= len(w) <= 3 and 2 <= len(r) <= 6 and all('\u4e00' <= ch <= '\u9fff' for ch in w):
                        sahen_candidates.append((r, w, cost))

print(f"  High-frequency kanji compounds collected: {len(sahen_candidates):,}")
# Rich productive Japanese verb/suffix/compound expansion
PROD_SUFFIXES_CORE = [
    ("する", "する"), ("した", "した"), ("して", "して"), ("される", "される"), ("できる", "できる"),
    ("しない", "しない"), ("します", "します"), ("しました", "しました"), ("している", "している"),
    ("ちゅう", "中"), ("ご", "後"), ("まえ", "前"), ("よう", "用"), ("しゃ", "者"),
    ("てき", "的"), ("か", "化"), ("せい", "性"), ("ど", "度"), ("りつ", "率"),
    ("りょく", "力"), ("かん", "感"), ("ほう", "法"), ("がた", "型"), ("ばん", "版"),
    ("しき", "式"), ("ひん", "品"), ("すう", "数"), ("ち", "値"), ("めい", "名"),
    ("ずみ", "済み"), ("まち", "待ち"), ("かのう", "可能"), ("たいおう", "対応"),
    ("きのう", "機能"), ("せってい", "設定"), ("がめん", "画面"), ("ほうほう", "方法"),
    ("いちらん", "一覧"), ("けっか", "結果"), ("りれき", "履歴"), ("じょうほう", "情報"),
]
prod_cnt = 0
seen_sahen = set()
for r, w, cost in sahen_candidates:
    if (r, w) in seen_sahen:
        continue
    seen_sahen.add((r, w))
    # Top frequency (cost < 5600) gets full 41 suffixes; others get top 16 suffixes
    sfx_list = PROD_SUFFIXES_CORE if cost < 5600 else PROD_SUFFIXES_CORE[:16]
    for sr, sw in sfx_list:
        add_entry(r + sr, w + sw, "複合", 24000 + (cost // 4))
        prod_cnt += 1
print(f"  Productive compound forms generated: {prod_cnt:,}")

def load_skk_okuri_nasi(path, cat, base_score, allow_digits=False):
    if not os.path.exists(path):
        return 0
    cnt = 0
    in_okuri_nasi = False
    with open(path, "r", encoding="euc_jp", errors="ignore") as f:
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
            if not allow_digits and any(ch.isdigit() for ch in reading):
                continue
            rest = line[sp + 1:].strip()
            if not rest.startswith("/") or not rest.endswith("/"):
                continue
            for rc in rest[1:-1].split("/"):
                if not rc:
                    continue
                semi = rc.find(";")
                word = rc[:semi].strip() if semi >= 0 else rc.strip()
                if not word or word.startswith("(") or "\t" in word or "#" in word:
                    continue
                add_entry(reading, word, cat, base_score)
                cnt += 1
    return cnt

print("[2/5] Loading all SKK okuri-nasi dicts + Mozc auxiliary dicts...")
for fname, cat, base_score, allow_digits in [
    ("SKK-JISYO.law", "法律", 55000, False),
    ("SKK-JISYO.zipcode", "住所", 40000, True),
    ("SKK-JISYO.office.zipcode", "事業所", 45000, True),
]:
    load_skk_okuri_nasi(os.path.join(v8_dict, fname), cat, base_score, allow_digits)

for fname, cat, base_score in [
    ("SKK-JISYO.pubdic+", "一般", 42000),
    ("SKK-JISYO.hukugougo", "複合語", 38000),
    ("SKK-JISYO.china_taiwan", "地名", 52000),
    ("SKK-JISYO.itaiji", "異体字", 60000),
    ("SKK-JISYO.JIS2", "JIS第2", 58000),
    ("SKK-JISYO.JIS3_4", "JIS第3-4", 62000),
    ("SKK-JISYO.assoc", "連想", 54000),
    ("SKK-JISYO.mazegaki", "交ぜ書き", 56000),
    ("SKK-JISYO.not_wrong", "慣用", 46000),
    ("SKK-JISYO.edict", "英和", 50000),
    ("SKK-JISYO.okinawa", "沖縄", 53000),
    ("SKK-JISYO.fullname", "人名", 48000),
    ("SKK-JISYO.propernoun", "固有名詞", 44000),
]:
    load_skk_okuri_nasi(os.path.join(v102_extra, fname), cat, base_score, False)

for fname, cat, base_score in [("mozc_symbol.tsv", "記号", 25000), ("mozc_emoticon.tsv", "顔文字", 28000)]:
    p = os.path.join(v102_extra, fname)
    if os.path.exists(p):
        with open(p, "r", encoding="utf-8", errors="ignore") as f:
            for line in f:
                line = line.rstrip("\r\n")
                if not line or line.startswith("#"):
                    continue
                cols = line.split("\t")
                if len(cols) >= 3:
                    val = cols[1].strip()
                    for r in cols[2].strip().split():
                        if r and val:
                            add_entry(r, val, cat, base_score)

p_emoji = os.path.join(v102_extra, "mozc_emoji.tsv")
if os.path.exists(p_emoji):
    with open(p_emoji, "r", encoding="utf-8", errors="ignore") as f:
        for line in f:
            line = line.rstrip("\r\n")
            if not line or line.startswith("#"):
                continue
            cols = line.split("\t")
            if len(cols) >= 3:
                emoji = cols[1].strip()
                for r in cols[2].strip().split():
                    if r and emoji:
                        add_entry(r, emoji, "絵文字", 22000)

p_sk = os.path.join(v103_extra, "mozc_single_kanji.tsv")
if os.path.exists(p_sk):
    with open(p_sk, "r", encoding="utf-8", errors="ignore") as f:
        for line in f:
            line = line.rstrip("\r\n")
            if not line or line.startswith("#"):
                continue
            cols = line.split("\t")
            if len(cols) >= 2:
                r = cols[0].strip()
                for idx, ch in enumerate(cols[1].strip()):
                    if r and ch:
                        add_entry(r, ch, "単漢字", 35000 + idx * 10)

p_rc = os.path.join(v103_extra, "mozc_reading_correction.tsv")
if os.path.exists(p_rc):
    with open(p_rc, "r", encoding="utf-8", errors="ignore") as f:
        for line in f:
            line = line.rstrip("\r\n")
            if not line or line.startswith("#"):
                continue
            cols = line.split("\t")
            if len(cols) >= 3:
                surf, wrong_r = cols[0].strip(), cols[1].strip()
                if surf and wrong_r:
                    add_entry(wrong_r, surf, "読み補正", 18000)

print("[3/5] Expanding ALL SKK-JISYO.L okuri-ari verbs & adjectives...")
OKURI_CONJ = {
    "k": ["く", "き", "か", "け", "こ", "いた", "いて", "かない", "きます", "ける", "けば", "こう", "きたい", "いている", "きました", "けません", "かなかった"],
    "g": ["ぐ", "ぎ", "が", "げ", "ご", "いだ", "いで", "がない", "ぎます", "げる", "げば", "ぎたい", "いでいる", "ぎました"],
    "s": ["す", "し", "さ", "せ", "そ", "した", "して", "さない", "します", "せる", "せば", "したい", "している", "しました", "しません"],
    "t": ["つ", "ち", "た", "て", "と", "った", "って", "たない", "ちます", "てる", "てば", "ちたい", "っている", "ちました"],
    "n": ["ぬ", "に", "な", "ね", "の", "んだ", "んで", "なない", "にます", "ねる"],
    "b": ["ぶ", "び", "ば", "べ", "ぼ", "んだ", "んで", "ばない", "びます", "べる", "べば", "びたい", "んでいる", "びました"],
    "m": ["む", "み", "ま", "め", "も", "んだ", "んで", "まない", "みます", "める", "めば", "みたい", "んでいる", "みました"],
    "r": ["る", "り", "ら", "れ", "ろ", "った", "って", "らない", "ります", "れる", "れば", "た", "て", "ない", "ます", "ている", "ました", "ません", "なかった"],
    "w": ["う", "い", "わ", "え", "お", "った", "って", "わない", "います", "える", "えば", "いたい", "っている", "いました"],
    "i": ["い", "く", "くなかった", "かった", "くて", "ければ", "さ", "そう", "すぎる", "くない"],
}
okuri_cnt = 0
p_skkl = os.path.join(v103_extra, "SKK-JISYO.L")
if os.path.exists(p_skkl):
    in_okuri_ari = False
    with open(p_skkl, "r", encoding="euc_jp", errors="ignore") as f:
        for line in f:
            line = line.rstrip("\r\n")
            if line.startswith(";; okuri-ari entries."):
                in_okuri_ari = True
                continue
            if line.startswith(";; okuri-nasi entries."):
                break
            if not in_okuri_ari or not line or line.startswith(";"):
                continue
            sp = line.find(" ")
            if sp <= 1:
                continue
            key = line[:sp].strip()
            okuri_ch = key[-1]
            stem_r = key[:-1]
            if okuri_ch not in OKURI_CONJ or not stem_r or any(c.isascii() for c in stem_r):
                continue
            rest = line[sp + 1:].strip()
            if not rest.startswith("/") or not rest.endswith("/"):
                continue
            suffixes = OKURI_CONJ[okuri_ch]
            for rc in rest[1:-1].split("/")[:10]:
                if not rc:
                    continue
                semi = rc.find(";")
                stem_w = rc[:semi].strip() if semi >= 0 else rc.strip()
                if not stem_w or stem_w.startswith("(") or "\t" in stem_w or "#" in stem_w:
                    continue
                for sfx in suffixes:
                    add_entry(stem_r + sfx, stem_w + sfx, "活用", 32000)
                    okuri_cnt += 1
print(f"  SKK okuri-ari conjugated forms generated: {okuri_cnt:,}")

print("[4/5] Sorting and writing expanded binary mmap dictionary (addy_dict.bin)...")
sorted_keys = sorted(dict_map.keys(), key=lambda s: [ord(ch) for ch in s])

index_records = []
data_chunks = []
data_offset = 0
total_entries = 0

for reading in sorted_keys:
    cands = dict_map[reading]
    cands.sort(key=lambda x: x[0])
    if len(cands) > 27:
        cands = cands[:27]

    r_bytes = reading.encode("utf-16-le")
    r_len = len(r_bytes) // 2
    r_off = data_offset
    data_chunks.append(r_bytes)
    data_offset += len(r_bytes)

    p_off = data_offset
    payload_parts = []
    for _, surf, ann in cands:
        s_b = surf.encode("utf-16-le")
        a_b = ann.encode("utf-16-le")
        payload_parts.append(struct.pack("<H", len(s_b) // 2))
        payload_parts.append(s_b)
        payload_parts.append(struct.pack("<H", len(a_b) // 2))
        payload_parts.append(a_b)
    payload_blob = b"".join(payload_parts)
    data_chunks.append(payload_blob)
    data_offset += len(payload_blob)

    index_records.append(struct.pack("<IHHII", r_off, r_len, len(cands), p_off, 0))
    total_entries += len(cands)

with open(jp_bin_out, "wb") as f:
    f.write(struct.pack("<4sIII", b"ADDY", 1, len(sorted_keys), total_entries))
    f.write(b"".join(index_records))
    f.write(b"".join(data_chunks))

print("[5/5] Building expanded English binary mmap dictionary (addy_en.bin with rich morphology)...")
en_base = set()
for en_path in [os.path.join(v8_dict, "english_dict.tsv"), os.path.join(v102_extra, "words_alpha_extra.txt")]:
    if not os.path.exists(en_path):
        continue
    with open(en_path, "r", encoding="utf-8", errors="ignore") as f:
        for line in f:
            w = line.strip().lower()
            if w and not w.startswith("#") and w.isascii() and w.isalpha():
                en_base.add(w)

en_set = set(en_base)
for w in en_base:
    n = len(w)
    if 3 <= n <= 14:
        if w.endswith(("s", "x", "z", "ch", "sh")):
            en_set.add(w + "es")
        elif w.endswith("y") and n >= 4 and w[-2] not in "aeiou":
            en_set.add(w[:-1] + "ies")
            en_set.add(w[:-1] + "ied")
            en_set.add(w[:-1] + "ier")
            en_set.add(w[:-1] + "iest")
            en_set.add(w[:-1] + "ily")
        else:
            en_set.add(w + "s")
        if w.endswith("e"):
            en_set.add(w + "d")
            en_set.add(w + "r")
            en_set.add(w + "st")
            if n >= 4:
                en_set.add(w[:-1] + "ing")
        else:
            en_set.add(w + "ed")
            en_set.add(w + "ing")
            en_set.add(w + "er")
            en_set.add(w + "est")
        if n >= 4:
            en_set.add(w + "ly")
            en_set.add(w + "ness")
            en_set.add(w + "able")

for w in [
    "gemini", "chatgpt", "openai", "anthropic", "claude", "vscode", "github", "gitlab",
    "typescript", "javascript", "kubernetes", "dockerfile", "terraform", "nextjs", "nodejs",
    "graphql", "webpack", "eslint", "prettier", "tailwind", "supabase", "vercel", "netlify",
    "cloudflare", "pytorch", "tensorflow", "langchain", "ollama", "deepseek", "llama",
    "mistral", "huggingface", "meltype", "azookey", "zenzai", "mozc", "addy", "winui", "wpf",
    "antigravity", "visualstudio", "googlechrome", "githubactions", "minecraft", "photoshop",
    "illustrator", "playwright", "vitest", "pytest", "storybook", "turborepo", "pnpm", "bun", "deno", "vite"
]:
    en_set.add(w)

en_words = sorted(en_set)
en_records = []
en_chunks = []
en_off = 0
for w in en_words:
    b = w.encode("ascii")
    en_records.append(struct.pack("<II", en_off, len(b)))
    en_chunks.append(b)
    en_off += len(b)

with open(en_bin_out, "wb") as f:
    f.write(struct.pack("<4sIII", b"ADEN", 1, len(en_records), 0))
    f.write(b"".join(en_records))
    f.write(b"".join(en_chunks))

elapsed = time.time() - t0
print(f"\nDONE in {elapsed:.1f}s!")
print(f"addy_dict.bin: {len(sorted_keys):,} unique readings, {total_entries:,} JP entries ({os.path.getsize(jp_bin_out):,} bytes)")
print(f"addy_en.bin:   {len(en_records):,} EN words ({os.path.getsize(en_bin_out):,} bytes)")
print(f"GRAND TOTAL IN BINARY DICTS: {total_entries + len(en_records):,} entries!")
