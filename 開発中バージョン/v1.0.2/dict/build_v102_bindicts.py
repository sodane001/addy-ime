# -*- coding: utf-8 -*-
import os
import struct
import time
import urllib.request

t0 = time.time()
v8_dict = r"d:\自作ソフト\Addy IME\開発中バージョン\v0.8.0\dict"
v102_dict = r"d:\自作ソフト\Addy IME\開発中バージョン\v1.0.2\dict"
extra_dir = os.path.join(v102_dict, "extra_sources")
os.makedirs(extra_dir, exist_ok=True)

jp_bin_out = os.path.join(v102_dict, "addy_dict.bin")
en_bin_out = os.path.join(v102_dict, "addy_en.bin")

def download_if_missing(url, dest):
    if os.path.exists(dest) and os.path.getsize(dest) > 0:
        return True
    try:
        req = urllib.request.Request(url, headers={"User-Agent": "AddyIME-DictBuilder/1.0.2"})
        with urllib.request.urlopen(req, timeout=25) as resp:
            data = resp.read()
        with open(dest, "wb") as f:
            f.write(data)
        print(f"  Downloaded {os.path.basename(dest)} ({len(data):,} bytes)")
        return True
    except Exception as e:
        print(f"  [Skip] {os.path.basename(dest)}: {e}")
        return False

print("[1/5] Fetching additional SKK, Mozc emoji/symbol/emoticon, and English dictionaries...")
skk_extra_urls = [
    ("SKK-JISYO.pubdic+", "https://raw.githubusercontent.com/skk-dev/dict/master/SKK-JISYO.pubdic%2B", "一般", 42000),
    ("SKK-JISYO.hukugougo", "https://raw.githubusercontent.com/skk-dev/dict/master/SKK-JISYO.hukugougo", "複合語", 38000),
    ("SKK-JISYO.china_taiwan", "https://raw.githubusercontent.com/skk-dev/dict/master/SKK-JISYO.china_taiwan", "地名", 52000),
    ("SKK-JISYO.itaiji", "https://raw.githubusercontent.com/skk-dev/dict/master/SKK-JISYO.itaiji", "異体字", 60000),
    ("SKK-JISYO.JIS2", "https://raw.githubusercontent.com/skk-dev/dict/master/SKK-JISYO.JIS2", "JIS第2", 58000),
    ("SKK-JISYO.JIS3_4", "https://raw.githubusercontent.com/skk-dev/dict/master/SKK-JISYO.JIS3_4", "JIS第3-4", 62000),
    ("SKK-JISYO.assoc", "https://raw.githubusercontent.com/skk-dev/dict/master/SKK-JISYO.assoc", "連想", 54000),
    ("SKK-JISYO.mazegaki", "https://raw.githubusercontent.com/skk-dev/dict/master/SKK-JISYO.mazegaki", "交ぜ書き", 56000),
    ("SKK-JISYO.not_wrong", "https://raw.githubusercontent.com/skk-dev/dict/master/SKK-JISYO.not_wrong", "慣用", 46000),
    ("SKK-JISYO.edict", "https://raw.githubusercontent.com/skk-dev/dict/master/SKK-JISYO.edict", "英和", 50000),
    ("SKK-JISYO.okinawa", "https://raw.githubusercontent.com/skk-dev/dict/master/SKK-JISYO.okinawa", "沖縄", 53000),
    ("SKK-JISYO.fullname", "https://raw.githubusercontent.com/skk-dev/dict/master/SKK-JISYO.fullname", "人名", 48000),
    ("SKK-JISYO.propernoun", "https://raw.githubusercontent.com/skk-dev/dict/master/SKK-JISYO.propernoun", "固有名詞", 44000),
]
for fname, url, _, _ in skk_extra_urls:
    download_if_missing(url, os.path.join(extra_dir, fname))

mozc_extra_urls = [
    ("mozc_symbol.tsv", "https://raw.githubusercontent.com/google/mozc/master/src/data/symbol/symbol.tsv"),
    ("mozc_emoticon.tsv", "https://raw.githubusercontent.com/google/mozc/master/src/data/emoticon/emoticon.tsv"),
    ("mozc_emoji.tsv", "https://raw.githubusercontent.com/google/mozc/master/src/data/emoji/emoji_data.tsv"),
]
for fname, url in mozc_extra_urls:
    download_if_missing(url, os.path.join(extra_dir, fname))

en_extra_urls = [
    ("words_alpha_extra.txt", "https://raw.githubusercontent.com/dwyl/english-words/master/words_alpha.txt"),
]
for fname, url in en_extra_urls:
    download_if_missing(url, os.path.join(extra_dir, fname))

# Map: reading -> list of (priority_score, surface, annotation)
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

print("[2/5] Loading base v0.8.0 system_dict.tsv + Mozc dictionary00..09 + v0.8.0 SKK dicts...")
v7_jp_path = os.path.join(v8_dict, "system_dict.tsv")
with open(v7_jp_path, "r", encoding="utf-8") as f:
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

def load_skk_file(path, cat, base_score, allow_digits=False):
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

for fname, cat, base_score, allow_digits in [
    ("SKK-JISYO.law", "法律", 55000, False),
    ("SKK-JISYO.zipcode", "住所", 40000, True),
    ("SKK-JISYO.office.zipcode", "事業所", 45000, True),
]:
    load_skk_file(os.path.join(v8_dict, fname), cat, base_score, allow_digits)

print("[3/5] Loading newly fetched SKK & Mozc symbol/emoticon/emoji dictionaries...")
new_skk_total = 0
for fname, _, cat, base_score in skk_extra_urls:
    c = load_skk_file(os.path.join(extra_dir, fname), cat, base_score, False)
    new_skk_total += c
print(f"  New SKK entries ingested: {new_skk_total:,}")

# Mozc symbol.tsv & emoticon.tsv (tab-separated: col1=value, col2=space-separated readings)
sym_total = 0
for fname, cat, base_score in [("mozc_symbol.tsv", "記号", 25000), ("mozc_emoticon.tsv", "顔文字", 28000)]:
    p = os.path.join(extra_dir, fname)
    if not os.path.exists(p):
        continue
    with open(p, "r", encoding="utf-8", errors="ignore") as f:
        for line in f:
            line = line.rstrip("\r\n")
            if not line or line.startswith("#"):
                continue
            cols = line.split("\t")
            if len(cols) >= 3:
                val = cols[1].strip()
                readings = cols[2].strip().split()
                for r in readings:
                    if r and val:
                        add_entry(r, val, cat, base_score)
                        sym_total += 1

# Mozc emoji_data.tsv (col0=codepoint, col1=emoji, col2=space-separated readings)
p_emoji = os.path.join(extra_dir, "mozc_emoji.tsv")
if os.path.exists(p_emoji):
    with open(p_emoji, "r", encoding="utf-8", errors="ignore") as f:
        for line in f:
            line = line.rstrip("\r\n")
            if not line or line.startswith("#"):
                continue
            cols = line.split("\t")
            if len(cols) >= 3:
                emoji = cols[1].strip()
                readings = cols[2].strip().split()
                for r in readings:
                    if r and emoji:
                        add_entry(r, emoji, "絵文字", 22000)
                        sym_total += 1
print(f"  Mozc symbol/emoticon/emoji entries ingested: {sym_total:,}")

# Curated modern 2024-2026 AI / IT / dev / daily words
modern_words = [
    ("えーあい", "AI", "IT"), ("じぇみに", "Gemini", "AI"), ("ちゃっとじーぴーてぃー", "ChatGPT", "AI"),
    ("くろーど", "Claude", "AI"), ("おーぷんえーあい", "OpenAI", "AI"), ("あんそろぴっく", "Anthropic", "AI"),
    ("ぎっとはぶ", "GitHub", "IT"), ("ぶいえすこーど", "VSCode", "IT"), ("ぱいそん", "Python", "IT"),
    ("たいぷすくりぷと", "TypeScript", "IT"), ("じゃばすくりぷと", "JavaScript", "IT"),
    ("らすと", "Rust", "IT"), ("どっかー", "Docker", "IT"), ("くばねてぃす", "Kubernetes", "IT"),
    ("ぷるりく", "プルリク", "IT"), ("ぷるりくえすと", "プルリクエスト", "IT"), ("こみっと", "コミット", "IT"),
    ("まーじ", "マージ", "IT"), ("ぶらんち", "ブランチ", "IT"), ("りぽじとり", "リポジトリ", "IT"),
    ("でぷろい", "デプロイ", "IT"), ("びるど", "ビルド", "IT"), ("でばっぐ", "デバッグ", "IT"),
    ("りふぁくたりんぐ", "リファクタリング", "IT"), ("ぷろむぷと", "プロンプト", "AI"),
    ("えーじぇんと", "エージェント", "AI"), ("ふぁいんちゅーにんぐ", "ファインチューニング", "AI"),
    ("とーくん", "トークン", "AI"), ("こんてきすと", "コンテキスト", "AI"),
    ("わーくすぺーす", "ワークスペース", "IT"), ("いんすとーらー", "インストーラー", "IT"),
    ("あっぷでーと", "アップデート", "IT"), ("りりーす", "リリース", "IT"),
    ("あでぃ", "Addy IME", "固有"), ("めるたいぷ", "Meltype", "固有"), ("もずく", "Mozc", "IT"),
    ("あずーきー", "azooKey", "固有"), ("ぜんざい", "Zenzai", "AI"),
    ("おつかれさまです", "お疲れ様です", "挨拶"), ("よろしくおねがいします", "よろしくお願いします", "挨拶"),
    ("ありがとうございます", "ありがとうございます", "挨拶"), ("もうしわけありません", "申し訳ありません", "挨拶"),
    ("しょうちしました", "承知しました", "ビジネス"), ("かくにんします", "確認します", "ビジネス"),
    ("きょうゆうします", "共有します", "ビジネス"), ("てんぷします", "添付します", "ビジネス"),
]
for r, w, c in modern_words:
    add_entry(r, w, c, -50000)

print("[4/5] Sorting and writing expanded binary mmap dictionary (addy_dict.bin)...")
sorted_keys = sorted(dict_map.keys(), key=lambda s: [ord(ch) for ch in s])

index_records = []
data_chunks = []
data_offset = 0
total_entries = 0

for reading in sorted_keys:
    cands = dict_map[reading]
    cands.sort(key=lambda x: x[0])
    # Expanded cap: up to 20 best candidates per reading!
    if len(cands) > 20:
        cands = cands[:20]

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

print("[5/5] Building expanded English binary mmap dictionary (addy_en.bin)...")
en_set = set()
for en_path in [os.path.join(v8_dict, "english_dict.tsv"), os.path.join(extra_dir, "words_alpha_extra.txt")]:
    if not os.path.exists(en_path):
        continue
    with open(en_path, "r", encoding="utf-8", errors="ignore") as f:
        for line in f:
            w = line.strip().lower()
            if w and not w.startswith("#") and w.isascii() and w.isalpha():
                en_set.add(w)

# Add modern tech / brand English tokens
for w in [
    "gemini", "chatgpt", "openai", "anthropic", "claude", "vscode", "github", "gitlab",
    "typescript", "javascript", "kubernetes", "dockerfile", "terraform", "nextjs", "nodejs",
    "graphql", "webpack", "eslint", "prettier", "tailwind", "supabase", "vercel", "netlify",
    "cloudflare", "pytorch", "tensorflow", "langchain", "ollama", "deepseek", "llama",
    "mistral", "huggingface", "meltype", "azookey", "zenzai", "mozc", "addy", "winui", "wpf"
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
