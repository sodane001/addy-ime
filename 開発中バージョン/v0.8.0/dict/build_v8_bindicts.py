# -*- coding: utf-8 -*-
import os
import re
import struct
import time

t0 = time.time()
base_dir = os.path.dirname(os.path.abspath(__file__))
v7_jp_path = os.path.join(base_dir, "system_dict.tsv")
v7_en_path = os.path.join(base_dir, "english_dict.tsv")
mozc_dir = os.path.join(base_dir, "mozc")

jp_bin_out = os.path.join(base_dir, "addy_dict.bin")
en_bin_out = os.path.join(base_dir, "addy_en.bin")

# Map: reading -> list of (priority_score, surface, annotation)
# Lower priority_score = appears earlier in candidate list
# -100000: Protected basics & Addy custom (emojis, symbols, IT/AI)
# 0..30000: Google Mozc OSS frequency cost!
# 50000+: SKK specialized dicts (geo, station, jinmei, zipcode, law)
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
                # Keep better (lower) score & non-empty annotation
                if score < sc or (not an and ann):
                    lst[idx] = (min(sc, score), sf, an if an else ann)
                return
        lst.append((score, surface, ann))

print("[1/4] Loading v0.7.0 system_dict.tsv (Addy custom + SKK L/geo/station/jinmei)...")
v7_count = 0
with open(v7_jp_path, "r", encoding="utf-8") as f:
    for line_no, line in enumerate(f):
        line = line.rstrip("\r\n")
        if not line or line.startswith("#"):
            continue
        cols = line.split("\t")
        if len(cols) >= 2:
            r, w = cols[0], cols[1]
            c = cols[2] if len(cols) >= 3 else ""
            # First ~2800 lines are protected basics + Addy custom emojis/symbols/IT
            score = -100000 + line_no if line_no < 2800 else 50000 + (line_no % 10000)
            add_entry(r, w, c, score)
            v7_count += 1
print(f"  v0.7.0 loaded: {v7_count} rows")

print("[2/4] Loading Google Mozc OSS dictionaries (dictionary00..09.txt)...")
mozc_count = 0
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
                    mozc_count += 1
print(f"  Mozc loaded: {mozc_count} rows")

print("[3/4] Loading extra SKK dictionaries (law, zipcode, office.zipcode)...")
extra_skk = [
    ("SKK-JISYO.law", "法律", 55000, False),
    ("SKK-JISYO.zipcode", "住所", 40000, True),
    ("SKK-JISYO.office.zipcode", "事業所", 45000, True),
]
extra_count = 0
for fname, cat, base_score, allow_digits in extra_skk:
    p = os.path.join(base_dir, fname)
    if not os.path.exists(p):
        continue
    in_okuri_nasi = False
    with open(p, "r", encoding="euc_jp", errors="ignore") as f:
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
                extra_count += 1
print(f"  Extra SKK loaded: {extra_count} rows")

print("[4/4] Sorting and writing binary mmap dictionary (addy_dict.bin)...")
# Sort keys by UTF-16LE code unit order (exact match for C++ std::wmemcmp on Windows wchar_t!)
sorted_keys = sorted(dict_map.keys(), key=lambda s: [ord(ch) for ch in s])

index_records = []
data_chunks = []
data_offset = 0
total_entries = 0

for reading in sorted_keys:
    cands = dict_map[reading]
    cands.sort(key=lambda x: x[0])
    # Keep up to 12 best candidates per reading
    if len(cands) > 12:
        cands = cands[:12]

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

# Build English binary mmap dictionary (addy_en.bin)
en_words = []
with open(v7_en_path, "r", encoding="utf-8") as f:
    for line in f:
        w = line.strip().lower()
        if w and not w.startswith("#"):
            en_words.append(w)
en_words = sorted(set(en_words))

en_records = []
en_chunks = []
en_off = 0
for w in en_words:
    b = w.encode("ascii", errors="ignore")
    if not b:
        continue
    en_records.append(struct.pack("<II", en_off, len(b)))
    en_chunks.append(b)
    en_off += len(b)

with open(en_bin_out, "wb") as f:
    f.write(struct.pack("<4sIII", b"ADEN", 1, len(en_records), 0))
    f.write(b"".join(en_records))
    f.write(b"".join(en_chunks))

elapsed = time.time() - t0
print(f"DONE in {elapsed:.1f}s!")
print(f"addy_dict.bin: {len(sorted_keys)} unique readings, {total_entries} JP entries ({os.path.getsize(jp_bin_out):,} bytes)")
print(f"addy_en.bin:   {len(en_records)} EN words ({os.path.getsize(en_bin_out):,} bytes)")
print(f"GRAND TOTAL IN BINARY DICTS: {total_entries + len(en_records):,} entries!")
