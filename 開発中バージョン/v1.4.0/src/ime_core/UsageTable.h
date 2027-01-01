#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>
#include "RankModel.h"

// v1.2.10 (ADDY_TUNE use1210): the usage table (addy_use.bin) - how often strings of 1 to 5 characters follow one another in
// everyday Japanese text. The word model (addy_stat.bin) knows the cost of a word and which parts of speech join; it does not
// know which WORDS stand next to each other, so it cannot tell 病院の薬を|飲む from 呑む or 市の補助 from 死の補助.
//   Cost() = how unusual a sentence looks: the sum over its characters of -ln P(character | the up to 4 characters before
//   it), the counts smoothed so that a string never seen falls back to its shorter ends (interpolated Kneser-Ney).
//   Together() = how well its words go together anywhere in the sentence (投稿 ... 写真, 幹事 ... 旅行), which the four
//   characters above cannot see: the sum over the pairs of its units (two neighbouring Kanji, a Kanji on its own, a Katakana
//   word) of ln(times seen in one sentence / times expected by chance); only pairs seen more often than that are listed.
//   Rare() = how rare a reading is for a spelling. The texts show spellings only: that 塩 or 弦 is a common word says nothing
//   about えん or つる.
// The file is written by dict\src\build_v1210_usage.py from sentences written for this project. Layout: header, then
// `slots` entries of 4 bytes: a 16-bit check value of the string, its cost and the cost of leaving it as a context (both
// quantised to 8 bits); then `pairSlots` entries of 4 bytes: a 24-bit check value of the pair and its score (8 bits); then
// `rareSlots` entries of 4 bytes: a 24-bit check value of spelling and reading and -500 ln P(reading | spelling) / 16.
// Open addressing; an all-zero entry is free.
// Version 6 (v1.2.11): the pairs are those of whole content words (AddyRank::Units), and three things follow: a second header, `unitSlots`
// entries of 4 bytes (24-bit check of a unit's text, 8 bits: its type and how often it occurs) with which a text without word
// boundaries is cut into units, `classSlots` entries of 8 bytes (16-bit check of a unit's key, up to 6 classes) and `weightSlots` entries of
// 4 bytes (24-bit check of a feature, 8 bits: its weight + 128) for the ranker.
class AddyUsageTable {
public:
#pragma pack(push, 1)
    struct Header {
        char magic[4];      // "ADUS"
        uint32_t version;   // 4; 5 = a counter after a number is a unit of its own, 6 = units are words (v1.2.11)
        uint32_t order;     // longest string
        uint32_t slots;
        uint32_t count;     // strings in the table
        float costUnit;     // nats per step of the quantised cost
        float leaveUnit;    // ... and of the cost of leaving the context
        float unknown;      // cost of a character that never occurs
        uint32_t pairSlots;
        uint32_t pairCount;
        float pairUnit;     // nats per step of a pair's score
        uint32_t rareSlots;
    };
    struct Entry { uint16_t check; uint8_t cost, leave; };
    struct RankHeader {     // version 6, right after the header. The factors turn everything into the word model's cost units.
        uint32_t unitSlots, unitCount, weightSlots, weightCount; // weightSlots 0 = no ranker
        float weightUnit;   // nats per step of a weight
        float capped;       // factor of the characters' cost
        float rare;         // ... of the cost of rare readings
        float own;          // ... of what a missing word of Addy's own list costs
        float pairs;        // cost units per nat of Together()
        float word;         // cost units per word
        float theta;        // cost units per nat of the weights
        float apart;        // a pair counts 1 / (1 + apart * (units between the two))
        uint32_t classSlots, classCount, classBits; // classBits: which features use the classes (AddyRank::Features)
        uint32_t solo;      // 1 = a SoloHeader stands at the end of the file
    };
    struct SoloHeader {     // the same factors for one clause typed on its own (AddyRank::Solo)
        float capped, rare, own, marked, word, theta; // marked: of the characters' cost as a whole sentence
        float reserved[2];
    };
#pragma pack(pop)
    static_assert(sizeof(Header) == 48 && sizeof(Entry) == 4 && sizeof(RankHeader) == 64 && sizeof(SoloHeader) == 32, "usage table layout");

    AddyUsageTable() = default;
    AddyUsageTable(const AddyUsageTable&) = delete;
    AddyUsageTable& operator=(const AddyUsageTable&) = delete;
    ~AddyUsageTable() { Close(); }

    bool Open(const std::wstring& path) {
        Close();
        _hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (_hFile == INVALID_HANDLE_VALUE) return false;
        LARGE_INTEGER size = {};
        if (!GetFileSizeEx(_hFile, &size) || size.QuadPart < (LONGLONG)sizeof(Header)) { Close(); return false; }
        _hMap = CreateFileMappingW(_hFile, nullptr, PAGE_READONLY, 0, 0, nullptr);
        if (!_hMap) { Close(); return false; }
        _base = static_cast<const uint8_t*>(MapViewOfFile(_hMap, FILE_MAP_READ, 0, 0, 0));
        if (!_base) { Close(); return false; }
        std::memcpy(&_h, _base, sizeof(Header));
        const auto unitOk = [](float u) { return u > 0.0f && u < 1.0f; };
        const bool words = _h.version == 6;
        if (words && size.QuadPart >= (LONGLONG)(sizeof(Header) + sizeof(RankHeader))) std::memcpy(&_k, _base + sizeof(Header), sizeof(RankHeader));
        else _k = RankHeader();
        const bool solo = words && _k.solo == 1 && _k.weightSlots && size.QuadPart >= (LONGLONG)(sizeof(Header) + sizeof(RankHeader) + sizeof(SoloHeader));
        if (solo) std::memcpy(&_s, _base + size.QuadPart - sizeof(SoloHeader), sizeof(SoloHeader));
        const auto factorOk = [](float x, float most) { return x >= 0.0f && x <= most; };
        if (std::memcmp(_h.magic, "ADUS", 4) != 0 || _h.version < 4 || _h.version > 6 || _h.order < 2 || _h.order > kMaxOrder || _h.slots < 1024 ||
            _h.count >= _h.slots || !unitOk(_h.costUnit) || !unitOk(_h.leaveUnit) || !(_h.unknown > 0.0f && _h.unknown < 100.0f) ||
            _h.pairSlots < 1024 || _h.pairCount >= _h.pairSlots || !unitOk(_h.pairUnit) || _h.rareSlots < 1024 ||
            (words && (_k.unitSlots < 1024 || _k.unitCount >= _k.unitSlots || (_k.weightSlots && (_k.weightSlots < 1024 || _k.weightCount >= _k.weightSlots)) || (_k.classSlots && (_k.classSlots < 1024 || _k.classCount >= _k.classSlots)) || !unitOk(_k.weightUnit) ||
                       !factorOk(_k.capped, 100.0f) || !factorOk(_k.rare, 100.0f) || !factorOk(_k.own, 100.0f) || !factorOk(_k.pairs, 10000.0f) || !factorOk(_k.word, 10000.0f) ||
                       !factorOk(_k.theta, 100000.0f) || !factorOk(_k.apart, 100.0f))) ||
            (words && _k.solo && (!solo || !factorOk(_s.capped, 100.0f) || !factorOk(_s.rare, 100.0f) || !factorOk(_s.own, 100.0f) || !factorOk(_s.marked, 100.0f) ||
                                  !factorOk(_s.word, 10000.0f) || !factorOk(_s.theta, 100000.0f))) ||
            (unsigned long long)size.QuadPart != sizeof(Header) + (words ? sizeof(RankHeader) : 0) + (solo ? sizeof(SoloHeader) : 0) +
                ((unsigned long long)_h.slots + _h.pairSlots + _h.rareSlots + _k.unitSlots + _k.weightSlots + 2ull * _k.classSlots) * 4ull) {
            Close();
            return false;
        }
        _e = reinterpret_cast<const Entry*>(_base + sizeof(Header) + (words ? sizeof(RankHeader) : 0));
        _p = reinterpret_cast<const uint32_t*>(_e + _h.slots);
        _r = _p + _h.pairSlots;
        if (words) {
            _u = _r + _h.rareSlots;
            if (_k.classSlots) _c = _u + _k.unitSlots;
            else _k.classBits = 0;
            if (_k.weightSlots) _w = _u + _k.unitSlots + 2 * (size_t)_k.classSlots;
        }
        return true;
    }

    void Close() {
        if (_base) { UnmapViewOfFile(_base); _base = nullptr; }
        if (_hMap) { CloseHandle(_hMap); _hMap = nullptr; }
        if (_hFile != INVALID_HANDLE_VALUE) { CloseHandle(_hFile); _hFile = INVALID_HANDLE_VALUE; }
        _e = nullptr;
        _p = _r = _u = _c = _w = nullptr;
        _k = RankHeader();
    }

    bool IsOpen() const { return _e != nullptr; }
    bool HasWords() const { return _u != nullptr; }   // version 6
    bool HasRanker() const { return _w != nullptr; }
    const RankHeader& Rank() const { return _k; }
    bool HasSolo() const { return _w != nullptr && _k.solo == 1; }
    const SoloHeader& Solo() const { return _s; }
    uint32_t Count() const { return _e ? _h.count : 0; }

    // The texts write numbers with Kanji (三時に): 3時に is looked up as that (10 -> 十, 25 -> 二十五, 0120 -> 〇一二〇).
    static bool HasDigit(std::wstring_view t) {
        for (const wchar_t c : t) if ((c >= L'0' && c <= L'9') || (c >= 0xFF10 && c <= 0xFF19)) return true;
        return false;
    }
    static std::wstring Numerals(std::wstring_view t) {
        static constexpr wchar_t kNum[] = L"〇一二三四五六七八九", kUnit[] = {0, L'十', L'百', L'千'};
        const auto digit = [](wchar_t c) { return c >= L'0' && c <= L'9' ? c - L'0' : c >= 0xFF10 && c <= 0xFF19 ? c - 0xFF10 : -1; };
        std::wstring out;
        for (size_t i = 0; i < t.size();) {
            if (digit(t[i]) < 0) { out += t[i++]; continue; }
            size_t e = i;
            while (e < t.size() && digit(t[e]) >= 0) ++e;
            const bool plain = e - i > 4 || (e - i > 1 && digit(t[i]) == 0) || e - i == 1;
            for (; i < e; ++i) {
                const int d = digit(t[i]);
                const size_t unit = e - 1 - i;
                if (plain) { out += kNum[d]; continue; }
                if (d > 1 || (d == 1 && unit == 0)) out += kNum[d];
                if (d && unit) out += kUnit[unit];
            }
        }
        return out;
    }

    // -ln P of the sentence `text` (without marks: ^ and $ are added here). 0 without a table.
    // begin / end = false: the text is a piece of a sentence whose beginning / end is not known.
    // No character costs more than `cap`, one marked in `inner` (same length as the text) no more than `capInner`.
    double Cost(std::wstring_view text, bool begin = true, bool end = true, double cap = 1e9, double capInner = 1e9, std::string_view inner = {}) const {
        if (!_e) return 0.0;
        std::wstring t;
        t.reserve(text.size() + 2);
        if (begin) t += L'^';
        t.append(text);
        if (end) t += L'$';
        double sum = 0.0;
        const size_t first = begin ? 1 : 0;
        for (size_t i = first; i < t.size(); ++i) {
            const double c = CharCost(t.data(), i), most = i - first < inner.size() && inner[i - first] ? capInner : cap;
            sum += c < most ? c : most;
        }
        return sum;
    }

    // The cost of every character of ^text$ (c[0] = 0). `row` holds the sentence asked for before it: where the two have the same
    // characters (many renderings of one reading), nothing is looked up again.
    struct Row { std::wstring t; std::vector<double> c; };
    void Costs(std::wstring_view text, Row& row) const {
        std::wstring t;
        t.reserve(text.size() + 2);
        t += L'^';
        t.append(text);
        t += L'$';
        std::vector<double> c(t.size(), 0.0);
        if (_e) {
            const std::wstring& o = row.t;
            const size_t most = t.size() < o.size() ? t.size() : o.size();
            size_t head = 0, tail = 0;
            while (head < most && t[head] == o[head]) ++head;
            while (tail < most && t[t.size() - 1 - tail] == o[o.size() - 1 - tail]) ++tail;
            for (size_t i = 1; i < t.size(); ++i) {
                if (i < head) c[i] = row.c[i];
                else if (i + tail >= t.size() + _h.order - 1) c[i] = row.c[i + o.size() - t.size()];
                else c[i] = CharCost(t.data(), i);
            }
        }
        row.t.swap(t);
        row.c.swap(c);
    }

    // How well the words of `text` go together (nats, 0 = no pair known).
    double Together(std::wstring_view text) const {
        if (!_p) return 0.0;
        if (_u) {
            std::vector<uint64_t> w;
            WordsOf(text, w);
            return Together(w);
        }
        std::vector<Unit> u;
        Units(text, u);
        uint32_t sum = 0;
        for (size_t i = 0; i < u.size(); ++i) {
            for (size_t j = i + 1; j < u.size(); ++j) {
                if (u[j].pos - u[i].pos <= 1) continue; // parts of one word
                const uint64_t h = Mix(u[i].hash + u[j].hash);
                uint32_t check = (uint32_t)(h >> 40);
                if (!check) check = 1;
                uint32_t p = (uint32_t)(((h & 0xffffffffull) * _h.pairSlots) >> 32);
                for (uint32_t step = 0; step < kMaxProbe && _p[p]; ++step, p = p + 1 < _h.pairSlots ? p + 1 : 0) {
                    if (_p[p] >> 8 == check) { sum += _p[p] & 255; break; }
                }
            }
        }
        return sum * (double)_h.pairUnit;
    }

    // The same for units (AddyRank::Units) in the order of the text, each once; `known`: pairs asked for before.
    struct PairMemo { uint64_t key[1024] = {}; uint8_t value[1024] = {}; };
    double Together(const std::vector<uint64_t>& u, PairMemo* known = nullptr) const {
        if (!_p) return 0.0;
        double sum = 0.0;
        for (size_t i = 0; i < u.size(); ++i) {
            for (size_t j = i + 1; j < u.size(); ++j) {
                const uint64_t h = Mix(u[i] + u[j]);
                uint32_t v = 0;
                if (known && known->key[h & 1023] == h) v = known->value[h & 1023];
                else {
                    v = Value(_p, _h.pairSlots, h);
                    if (known) { known->key[h & 1023] = h; known->value[h & 1023] = (uint8_t)v; }
                }
                if (v) sum += v / (1.0 + (double)_k.apart * (double)(j - i - 1));
            }
        }
        return sum * (double)_h.pairUnit;
    }

    // The units of a text without word boundaries (what was committed before, a clause after a rule changed it): the longest known
    // word from each Kanji on, Katakana words, counters after a number.
    void WordsOf(std::wstring_view t, std::vector<uint64_t>& out) const {
        const auto add = [&](uint64_t h) {
            for (const uint64_t x : out) if (x == h) return;
            out.push_back(h);
        };
        const auto kata = [](wchar_t c) { return (c >= 0x30A1 && c <= 0x30F4) || c == 0x30FC; };
        std::wstring key;
        for (size_t i = 0; i < t.size();) {
            if (kata(t[i])) {
                size_t e = i;
                while (e < t.size() && kata(t[e])) ++e;
                if (e - i >= 2) { key = L'n'; key += t.substr(i, e - i); add(AddyRank::Hash(key)); }
                i = e;
                continue;
            }
            if (!AddyRank::IsKanji(t[i])) { ++i; continue; }
            if (IsCounted(t, i)) { key = L"C〇"; key += t[i]; add(AddyRank::Hash(key)); ++i; continue; }
            if (IsNumeral(t[i]) && i + 1 < t.size() && (IsNumeral(t[i + 1]) || IsCounted(t, i + 1))) { ++i; continue; }
            size_t next = i + 1;
            for (size_t len = std::min<size_t>(8, t.size() - i); len >= 1; --len) {
                const std::wstring_view s = t.substr(i, len);
                bool word = true;
                for (const wchar_t c : s) if (!AddyRank::IsKanji(c) && !(c >= 0x3041 && c <= 0x3096)) { word = false; break; }
                const uint32_t v = word ? Value(_u, _k.unitSlots, AddyRank::Hash(s)) : 0;
                if (!v) continue;
                key = L"?nvj"[v >> 5 & 3];
                key += s;
                add(AddyRank::Hash(key));
                for (size_t q = len; q > 0; --q) if (AddyRank::IsKanji(s[q - 1])) { next = i + q; break; }
                break;
            }
            i = next;
        }
    }

    // The classes of the content words, as far as they are written down.
    void Classes(std::vector<AddyRank::Unit>& u) const {
        if (!_c) return;
        for (AddyRank::Unit& x : u) {
            uint32_t check = (uint32_t)(x.key >> 48), p = (uint32_t)(((x.key & 0xffffffffull) * _k.classSlots) >> 32);
            if (!check) check = 1;
            for (uint32_t step = 0; step < kMaxProbe && _c[2 * (size_t)p]; ++step, p = p + 1 < _k.classSlots ? p + 1 : 0) {
                const uint32_t a = _c[2 * (size_t)p], b = _c[2 * (size_t)p + 1];
                if (a >> 16 != check) continue;
                const uint8_t c[AddyRank::kMostClasses] = { (uint8_t)(a >> 8), (uint8_t)a, (uint8_t)(b >> 24), (uint8_t)(b >> 16), (uint8_t)(b >> 8), (uint8_t)b };
                for (x.classes = 0; x.classes < AddyRank::kMostClasses && c[x.classes]; ++x.classes) x.cls[x.classes] = c[x.classes];
                break;
            }
        }
    }

    // The sum of the ranker's weights of a rendering, in nats (> 0 = more probable). The units with their classes.
    struct WeightMemo { uint64_t key[4096] = {}; int8_t value[4096] = {}; };
    double Weight(const std::vector<AddyRank::Word>& w, const std::vector<AddyRank::Unit>& u, bool begins, bool ends, WeightMemo& known, bool solo = false) const {
        if (!_w) return 0.0;
        int sum = 0;
        AddyRank::Features(w, u, begins, ends, _k.classBits, [&](uint64_t h) {
            if (solo) h = AddyRank::Solo(h);
            const size_t k = h & 4095;
            if (known.key[k] != h) {
                const uint32_t v = Value(_w, _k.weightSlots, h);
                known.key[k] = h;
                known.value[k] = v ? (int8_t)((int)v - 128) : 0;
            }
            sum += known.value[k];
        });
        return sum * (double)_k.weightUnit;
    }

    // How rare it is that `spelling` is read `reading`, in the word model's cost units (-500 ln P(reading | spelling)); 0 = a usual
    // reading, or not known.
    int Rare(std::wstring_view spelling, std::wstring_view reading) const {
        if (!_r) return 0;
        return (int)Value(_r, _h.rareSlots, Mix(Hash(spelling.data(), spelling.size()) * 3 + Hash(reading.data(), reading.size()))) * 16;
    }

private:
    static constexpr uint32_t kMaxOrder = 8;
    static constexpr uint32_t kMaxProbe = 4096; // longest run of taken entries looked through (the builder checks it): a damaged
                                                // file without free entries must not hang the conversion

    // The 8-bit value of `h` in a table of 24-bit check values, 0 = not there.
    static uint32_t Value(const uint32_t* table, uint32_t slots, uint64_t h) {
        uint32_t check = (uint32_t)(h >> 40);
        if (!check) check = 1;
        uint32_t p = (uint32_t)(((h & 0xffffffffull) * slots) >> 32);
        for (uint32_t step = 0; step < kMaxProbe && table[p]; ++step, p = p + 1 < slots ? p + 1 : 0) if (table[p] >> 8 == check) return table[p] & 255;
        return 0;
    }

    struct Unit { uint64_t hash; int pos; };

    // v1.2.11: what is counted tells 三階 from 三回 and 五件 from 五軒, the number does not: 〇階 stands for a counter after any number (also 3階, 何階, 数件).
    static bool IsNumeral(wchar_t c) { return std::wstring_view(L"〇一二三四五六七八九十百千万何数").find(c) != std::wstring_view::npos || (c >= L'0' && c <= L'9') || (c >= 0xFF10 && c <= 0xFF19); }
    static bool IsCounted(std::wstring_view t, size_t p) { // is t[p] a counter with a number before it?
        if (p == 0 || p >= t.size() || !IsNumeral(t[p - 1]) || std::wstring_view(L"階回件軒個戸本冊枚台匹頭羽杯着足円年月日時分秒週歳才度番点票勝敗連打球塁位級段章節条項課歩周倍割品字文句曲巻話部機隻棟基株袋箱束玉粒滴切皿膳食泊夜晩世組班列行号室名様社校店館園畳坪便通口問席戦車両限期層発人").find(t[p]) == std::wstring_view::npos) return false;
        return !(t[p - 1] == L'一' && !(p > 1 && IsNumeral(t[p - 2])) && std::wstring_view(L"番方部切杯気段度日人口歩句連周組列行席層口発戦").find(t[p]) != std::wstring_view::npos); // 一番, 一方, 一度: words
    }

    // Two neighbouring Kanji, a Kanji on its own, a Katakana word (2+), each once, in the order of the text.
    void Units(std::wstring_view t, std::vector<Unit>& out) const {
        auto kind = [&](size_t i) { return i >= t.size() ? 0 : (t[i] >= 0x4E00 && t[i] <= 0x9FA5) || t[i] == 0x3005 ? 1 : (t[i] >= 0x30A1 && t[i] <= 0x30F4) || t[i] == 0x30FC ? 2 : 0; };
        auto add = [&](size_t p, size_t n) {
            const uint64_t h = Hash(t.data() + p, n);
            for (const auto& x : out) if (x.hash == h) return;
            out.push_back({ h, (int)p });
        };
        const bool numbers = _h.version == 5;
        auto count = [&](size_t p) { // 〇階
            const wchar_t c[2] = { L'〇', t[p] };
            const uint64_t h = Hash(c, 2);
            for (const auto& x : out) if (x.hash == h) return;
            out.push_back({ h, (int)p });
        };
        for (size_t i = 0; i < t.size();) {
            const int k = kind(i);
            size_t e = i + 1;
            if (k) while (kind(e) == k) ++e;
            if (numbers && k == 1) {
                if (IsCounted(t, i)) count(i); // 3階
                else if (e - i == 1) add(i, 1);
                for (size_t p = i; p + 1 < e; ++p) {
                    if (IsCounted(t, p + 1)) count(p + 1);
                    else if (!(IsNumeral(t[p]) && IsNumeral(t[p + 1]))) add(p, 2);
                }
            }
            else if (k == 1 && e - i == 1) add(i, 1);
            else if (k == 1) for (size_t p = i; p + 1 < e; ++p) add(p, 2);
            else if (k == 2 && e - i >= 2) add(i, e - i);
            i = e;
        }
    }

    static uint64_t Mix(uint64_t h) {
        h ^= h >> 33; h *= 0xff51afd7ed558ccdull; h ^= h >> 33; h *= 0xc4ceb9fe1a85ec53ull; h ^= h >> 33;
        return h;
    }

    static uint64_t Hash(const wchar_t* s, size_t n) {
        uint64_t h = 0xcbf29ce484222325ull;
        for (size_t i = 0; i < n; ++i) { h ^= (uint16_t)s[i]; h *= 0x100000001b3ull; }
        return Mix(h);
    }

    // -ln P(t[i] | the characters before it).
    double CharCost(const wchar_t* t, size_t i) const {
        size_t k = i + 1 < _h.order ? i + 1 : _h.order;
        double left = 0.0;
        for (; k >= 1; --k) {
            const wchar_t* g = t + (i + 1 - k);
            if (const Entry* e = Find(g, k)) return left + e->cost * (double)_h.costUnit;
            if (k > 1) if (const Entry* c = Find(g, k - 1)) left += c->leave * (double)_h.leaveUnit;
        }
        return left + _h.unknown;
    }

    const Entry* Find(const wchar_t* s, size_t n) const {
        const uint64_t h = Hash(s, n);
        uint16_t check = (uint16_t)(h >> 32);
        if (!check) check = 1;
        uint32_t p = (uint32_t)(((h & 0xffffffffull) * _h.slots) >> 32);
        for (uint32_t step = 0; step < kMaxProbe; ++step, p = p + 1 < _h.slots ? p + 1 : 0) {
            if (!_e[p].check) return nullptr;       // a free entry ends the search
            if (_e[p].check == check) return &_e[p];
        }
        return nullptr;
    }

    HANDLE _hFile = INVALID_HANDLE_VALUE;
    HANDLE _hMap = nullptr;
    const uint8_t* _base = nullptr;
    const Entry* _e = nullptr;
    const uint32_t* _p = nullptr;
    const uint32_t* _r = nullptr;
    const uint32_t* _u = nullptr;
    const uint32_t* _c = nullptr;
    const uint32_t* _w = nullptr;
    Header _h = {};
    RankHeader _k = {};
    SoloHeader _s = {};
};