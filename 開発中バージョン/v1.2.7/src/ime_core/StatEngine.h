#pragma once
// Addy IME v1.2.1: statistical whole-sentence conversion engine.
//
// A word lattice is built over the reading from addy_stat.bin (every homophone with its part of speech and
// frequency cost) and the path minimising  sum(word cost) + sum(connection cost(prev.rid, next.lid))  is found
// with Viterbi. Clause (bunsetsu) boundaries come from the compiled segmenter rules.
// The model data is the Mozc OSS dictionary + connection matrix (see dict/src/build_v121_stat.py and TERMS).
//
// Unlike the heuristic lattice in Dictionary.h (ViterbiDecode: one top candidate per reading, cost = f(length)),
// this lattice knows how frequent each word is and which parts of speech follow each other.
#include <windows.h>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <deque>
#include <string>
#include <string_view>
#include <vector>

#pragma pack(push, 1)
struct AddyStatHeader {
    char magic[4]; // "ADST"
    uint32_t version;
    uint32_t posCount;
    uint32_t keyCount;
    uint32_t tokenCount;
    uint32_t connOffset;
    uint32_t rowClassOffset;
    uint32_t rowBitsOffset;
    uint32_t rowClassCount;
    uint32_t posGroupOffset;
    uint32_t keyIndexOffset;
    uint32_t tokenOffset;
    uint32_t keyPoolOffset;
    uint32_t surfPoolOffset;
    uint32_t fileSize;
    uint32_t reserved;
};

struct AddyStatKeyRecord {
    uint32_t keyOff;     // wchar_t units into the key pool
    uint16_t keyLen;
    uint16_t tokenCount;
    uint32_t tokenStart;
};

struct AddyStatToken {
    uint16_t lid;
    uint16_t rid;
    int16_t cost;
    uint16_t surfLen;
    uint32_t surfOff;    // wchar_t units into the surface pool
};
#pragma pack(pop)

class MappedStatDict {
public:
    // Coarse part-of-speech groups (POS_GROUPS in build_v121_stat.py).
    enum Group : uint8_t {
        G_BOS = 0, G_OTHER, G_FILLER, G_ADVERB, G_AUX, G_PARTICLE, G_VERB, G_VERB_DEP, G_VERB_SUFFIX,
        G_NOUN, G_NOUN_SUFFIX, G_NUMBER, G_NOUN_DEP, G_ADJ, G_ADJ_DEP, G_ADJ_SUFFIX,
        G_INTERJ, G_CONJ, G_PREFIX, G_SYMBOL, G_ADNOMINAL, G_PROPER, G_SAHEN, G_NA_ADJ, G_PRONOUN, G_ADV_NOUN
    };
    // POS ids of the bundled id.def (asserted by build_v121_stat.py).
    static constexpr uint16_t kIdNoun = 1851;     // 名詞,一般
    static constexpr uint16_t kIdNumber = 2044;   // 名詞,数,アラビア数字
    static constexpr uint16_t kIdAlpha = 2643;    // 記号,アルファベット
    static constexpr uint16_t kIdSymbol = 2644;   // 記号,一般
    static constexpr uint16_t kIdExclaim = 2645;  // 記号,句点 "!"
    static constexpr uint16_t kIdQuestion = 2648; // 記号,句点 "?"

    MappedStatDict() = default;
    ~MappedStatDict() { Close(); }
    MappedStatDict(const MappedStatDict&) = delete;
    MappedStatDict& operator=(const MappedStatDict&) = delete;

    bool Open(const std::wstring& path) {
        Close();
        _hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (_hFile == INVALID_HANDLE_VALUE) return false;
        LARGE_INTEGER fsz = {};
        if (!GetFileSizeEx(_hFile, &fsz) || fsz.QuadPart < (LONGLONG)sizeof(AddyStatHeader) || fsz.QuadPart > 0x7FFFFFFF) {
            Close(); return false;
        }
        size_t fileSize = (size_t)fsz.QuadPart;
        _hMap = CreateFileMappingW(_hFile, nullptr, PAGE_READONLY, 0, 0, nullptr);
        if (!_hMap) { Close(); return false; }
        _base = static_cast<const uint8_t*>(MapViewOfFile(_hMap, FILE_MAP_READ, 0, 0, 0));
        if (!_base) { Close(); return false; }

        const auto* h = reinterpret_cast<const AddyStatHeader*>(_base);
        const uint64_t n = h->posCount;
        const uint64_t rowBytes = (n + 7) / 8;
        bool ok = std::memcmp(h->magic, "ADST", 4) == 0 && h->version == 1 && h->fileSize == fileSize &&
                  n >= 2672 && n <= 4096 && h->keyCount > 0 && h->rowClassCount > 0 &&
                  (uint64_t)h->connOffset + n * n * 2 <= fileSize &&
                  (uint64_t)h->rowClassOffset + n * 2 <= fileSize &&
                  (uint64_t)h->rowBitsOffset + (uint64_t)h->rowClassCount * rowBytes <= fileSize &&
                  (uint64_t)h->posGroupOffset + n <= fileSize &&
                  (uint64_t)h->keyIndexOffset + (uint64_t)h->keyCount * sizeof(AddyStatKeyRecord) <= fileSize &&
                  (uint64_t)h->tokenOffset + (uint64_t)h->tokenCount * sizeof(AddyStatToken) <= fileSize &&
                  h->keyPoolOffset <= h->surfPoolOffset && h->surfPoolOffset <= fileSize;
        if (!ok) { Close(); return false; }

        _n = (uint32_t)n;
        _rowBytes = (uint32_t)rowBytes;
        _rowClassCount = h->rowClassCount;
        _keyCount = h->keyCount;
        _tokenCount = h->tokenCount;
        _conn = reinterpret_cast<const int16_t*>(_base + h->connOffset);
        _rowClass = reinterpret_cast<const uint16_t*>(_base + h->rowClassOffset);
        _rowBits = _base + h->rowBitsOffset;
        _groups = _base + h->posGroupOffset;
        _index = reinterpret_cast<const AddyStatKeyRecord*>(_base + h->keyIndexOffset);
        _tokens = reinterpret_cast<const AddyStatToken*>(_base + h->tokenOffset);
        _keyPool = reinterpret_cast<const wchar_t*>(_base + h->keyPoolOffset);
        _keyPoolLen = (h->surfPoolOffset - h->keyPoolOffset) / 2;
        _surfPool = reinterpret_cast<const wchar_t*>(_base + h->surfPoolOffset);
        _surfPoolLen = (uint32_t)((fileSize - h->surfPoolOffset) / 2);
        // Optional section (header.reserved = its offset): u16 prefixPenalty[N], u16 suffixPenalty[N] from boundary.def.
        _prefixPen = _suffixPen = nullptr;
        if (h->reserved >= sizeof(AddyStatHeader) && (uint64_t)h->reserved + n * 4 <= h->keyPoolOffset) {
            _prefixPen = reinterpret_cast<const uint16_t*>(_base + h->reserved);
            _suffixPen = _prefixPen + n;
        }
        return true;
    }

    void Close() {
        if (_base) { UnmapViewOfFile(_base); _base = nullptr; }
        if (_hMap) { CloseHandle(_hMap); _hMap = nullptr; }
        if (_hFile != INVALID_HANDLE_VALUE) { CloseHandle(_hFile); _hFile = INVALID_HANDLE_VALUE; }
        _conn = nullptr; _rowClass = nullptr; _rowBits = nullptr; _groups = nullptr;
        _index = nullptr; _tokens = nullptr; _keyPool = nullptr; _surfPool = nullptr;
        _prefixPen = _suffixPen = nullptr;
        _n = _rowBytes = _rowClassCount = _keyCount = _tokenCount = _keyPoolLen = _surfPoolLen = 0;
    }

    bool IsOpen() const { return _base != nullptr; }
    uint32_t PosCount() const { return _n; }
    uint32_t KeyCount() const { return _keyCount; }
    uint32_t TokenCount() const { return _tokenCount; }

    int Conn(uint16_t rid, uint16_t lid) const {
        if (rid >= _n || lid >= _n) return 10000;
        return _conn[(size_t)rid * _n + lid];
    }
    // True when a clause (bunsetsu) boundary lies between a word ending in `rid` and a word starting with `lid`.
    bool IsBoundary(uint16_t rid, uint16_t lid) const {
        if (rid >= _n || lid >= _n) return true;
        uint16_t rc = _rowClass[rid];
        if (rc >= _rowClassCount) return true;
        const uint8_t* row = _rowBits + (size_t)rc * _rowBytes;
        return ((row[lid >> 3] >> (lid & 7)) & 1) != 0;
    }
    uint8_t GroupOf(uint16_t id) const { return id < _n ? _groups[id] : (uint8_t)G_OTHER; }
    // Sentence-edge penalties (Mozc boundary.def): extra cost of a word that starts / ends the whole input.
    bool HasEdgePenalties() const { return _prefixPen != nullptr; }
    int PrefixPenalty(uint16_t lid) const { return (_prefixPen && lid < _n) ? _prefixPen[lid] : 0; }
    int SuffixPenalty(uint16_t rid) const { return (_suffixPen && rid < _n) ? _suffixPen[rid] : 0; }

    // Common-prefix cursor over the sorted key index: [lo, hi) = every key that starts with the prefix so far.
    struct Cursor { uint32_t lo = 0, hi = 0, depth = 0; };
    Cursor Root() const { Cursor c; c.lo = 0; c.hi = _keyCount; c.depth = 0; return c; }

    // Extends the prefix by one character. Returns false when no key has the new prefix.
    bool Advance(Cursor& c, wchar_t ch) const {
        uint32_t lo = c.lo, hi = c.hi;
        if (lo < hi && _index[lo].keyLen == c.depth) ++lo; // the exact key sorts first; it has no next character
        uint32_t a = lo, b = hi;
        while (a < b) {
            uint32_t m = a + (b - a) / 2;
            if (KeyChar(m, c.depth) < ch) a = m + 1; else b = m;
        }
        uint32_t first = a;
        b = hi;
        while (a < b) {
            uint32_t m = a + (b - a) / 2;
            if (KeyChar(m, c.depth) <= ch) a = m + 1; else b = m;
        }
        c.lo = first; c.hi = a; ++c.depth;
        return first < a;
    }

    // Tokens of the key equal to the current prefix (nullptr when the prefix is not itself a key).
    const AddyStatToken* Exact(const Cursor& c, uint32_t& count) const {
        count = 0;
        if (c.lo >= c.hi || c.depth == 0) return nullptr;
        const auto& rec = _index[c.lo];
        if (rec.keyLen != c.depth) return nullptr;
        if ((uint64_t)rec.tokenStart + rec.tokenCount > _tokenCount) return nullptr;
        count = rec.tokenCount;
        return _tokens + rec.tokenStart;
    }

    const AddyStatToken* Lookup(std::wstring_view key, uint32_t& count) const {
        count = 0;
        if (!IsOpen() || key.empty()) return nullptr;
        Cursor c = Root();
        for (wchar_t ch : key) if (!Advance(c, ch)) return nullptr;
        return Exact(c, count);
    }

    std::wstring_view Surface(const AddyStatToken& t) const {
        if ((uint64_t)t.surfOff + t.surfLen > _surfPoolLen) return std::wstring_view();
        return std::wstring_view(_surfPool + t.surfOff, t.surfLen);
    }

private:
    wchar_t KeyChar(uint32_t idx, uint32_t depth) const {
        const auto& rec = _index[idx];
        if (depth >= rec.keyLen || (uint64_t)rec.keyOff + depth >= _keyPoolLen) return 0;
        return _keyPool[rec.keyOff + depth];
    }

    HANDLE _hFile = INVALID_HANDLE_VALUE;
    HANDLE _hMap = nullptr;
    const uint8_t* _base = nullptr;
    const int16_t* _conn = nullptr;
    const uint16_t* _rowClass = nullptr;
    const uint8_t* _rowBits = nullptr;
    const uint8_t* _groups = nullptr;
    const AddyStatKeyRecord* _index = nullptr;
    const AddyStatToken* _tokens = nullptr;
    const wchar_t* _keyPool = nullptr;
    const wchar_t* _surfPool = nullptr;
    const uint16_t* _prefixPen = nullptr;
    const uint16_t* _suffixPen = nullptr;
    uint32_t _n = 0, _rowBytes = 0, _rowClassCount = 0, _keyCount = 0, _tokenCount = 0, _keyPoolLen = 0, _surfPoolLen = 0;
};

// A word injected into the lattice from outside the model: user dictionary, learned words, curated new words.
struct StatExtraWord {
    size_t start = 0;
    size_t len = 0;
    std::wstring surface;
    uint16_t lid = MappedStatDict::kIdNoun;
    uint16_t rid = MappedStatDict::kIdNoun;
    int cost = 3000;
    uint8_t source = 1; // StatLattice::SRC_*
};

struct StatWord {
    size_t start = 0, end = 0;
    std::wstring surface;
    uint16_t lid = 0, rid = 0;
    int wcost = 0;
    uint8_t source = 0;
};

struct StatSegment {
    size_t start = 0, end = 0; // reading offsets
    std::wstring reading;
    std::wstring surface;
    bool hasUserWord = false;
    size_t firstWord = 0, wordCount = 0; // into StatResult::words
};

struct StatResult {
    int cost = 0;
    std::vector<StatWord> words;
    std::vector<StatSegment> segments;
    std::wstring Text() const { std::wstring t; for (const auto& w : words) t += w.surface; return t; }
};

class StatLattice {
public:
    enum : uint8_t { SRC_DICT = 0, SRC_USER = 1, SRC_LEARN = 2, SRC_EXTRA = 3, SRC_UNKNOWN = 4, SRC_RUN = 5 };
    static constexpr int kInf = 1 << 29;
    static constexpr size_t kMaxReading = 120;
    static constexpr size_t kMaxWordLen = 40;
    bool edgePenalties = true; // apply boundary.def prefix / suffix penalties at the ends of the reading
    // v1.2.7 (seg127): context-dependent connection adjustments (0 = off).
    //  omitPen: a noun directly followed by an independent verb / adjective whose reading starts with the kana of a
    //    particle (高速|運んでいた for こうそくはこんでいた, 妹|似合いました): the particle was most likely typed.
    //  counterVerb: a counter directly followed by an independent verb (三合|炊く, 七分|焼く) costs this much less.
    int omitPen = 0;
    int omitMask = 1;   // which particle kana: 1 は, 2 が, 4 に, 8 で, 16 と, 32 も
    int omitNN = 0;     // the same, smaller, for a noun followed by a noun / prefix starting with は (先週|初間に -> 先週は|妻に)
    int counterVerb = 0;
    std::vector<char> numEnd; // counterVerb applies only where numEnd[pos] (the end of a numeral phrase) is set

    struct Node {
        uint32_t start = 0, end = 0;
        uint16_t lid = 0, rid = 0;
        int32_t wcost = 0;
        const wchar_t* surf = nullptr;
        uint32_t surfLen = 0;
        int32_t fwd = kInf;  // best cost from BOS through this node (inclusive)
        int32_t bwd = kInf;  // best cost from the end of this node to EOS (exclusive of this node)
        int32_t prev = -1;
        uint8_t source = SRC_DICT;
    };

    static bool IsHiragana(wchar_t c) { return (c >= 0x3041 && c <= 0x3096) || c == 0x30FC; }
    static bool IsKatakana(wchar_t c) { return (c >= 0x30A1 && c <= 0x30FA) || c == 0x30FC; }
    static bool IsKanji(wchar_t c) { return (c >= 0x4E00 && c <= 0x9FFF) || c == 0x3005; }
    static bool IsDigit(wchar_t c) { return c >= L'0' && c <= L'9'; }
    static bool IsAsciiAlpha(wchar_t c) { return (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z'); }

    // Builds the lattice and runs the forward (and backward) Viterbi pass. Returns false when the reading is
    // empty / too long or the model is not loaded.
    bool Build(const MappedStatDict& d, std::wstring_view reading, const std::vector<StatExtraWord>& extras) {
        _d = &d;
        _reading.assign(reading.data(), reading.size());
        _nodes.clear();
        _owned.clear();
        _best = kInf;
        _bestLast = -1;
        const size_t n = _reading.size();
        if (!d.IsOpen() || n == 0 || n > kMaxReading) return false;
        _beginAt.assign(n + 1, {});
        _endAt.assign(n + 1, {});

        for (size_t i = 0; i < n; ++i) {
            const wchar_t c0 = _reading[i];
            bool haveLen1 = false;

            // 1. Model words: common-prefix search.
            MappedStatDict::Cursor cur = d.Root();
            for (size_t len = 1; i + len <= n && len <= kMaxWordLen; ++len) {
                wchar_t ch = _reading[i + len - 1];
                if (ch == L'！') ch = L'!'; else if (ch == L'？') ch = L'?';
                if (!d.Advance(cur, ch)) break;
                uint32_t cnt = 0;
                const AddyStatToken* toks = d.Exact(cur, cnt);
                for (uint32_t k = 0; k < cnt; ++k) {
                    std::wstring_view sv = d.Surface(toks[k]);
                    if (sv.empty()) continue;
                    if (len == 1 && (c0 == L'！' || c0 == L'？')) {
                        AddOwned(i, 1, std::wstring(1, c0), toks[k].lid, toks[k].rid, toks[k].cost, SRC_DICT);
                    } else {
                        Add(i, len, sv.data(), (uint32_t)sv.size(), toks[k].lid, toks[k].rid, toks[k].cost, SRC_DICT);
                    }
                    if (len == 1) haveLen1 = true;
                }
            }

            // 2. Runs the model has no reading for: Katakana, kanji, digits, Latin letters typed as-is.
            if (!IsHiragana(c0)) {
                size_t j = i + 1;
                uint16_t id = MappedStatDict::kIdNoun;
                int cost = 5200;
                if (IsDigit(c0)) {
                    while (j < n && (IsDigit(_reading[j]) || ((_reading[j] == L'.' || _reading[j] == L',') && j + 1 < n && IsDigit(_reading[j + 1])))) ++j;
                    id = MappedStatDict::kIdNumber; cost = 2200;
                } else if (IsAsciiAlpha(c0)) {
                    while (j < n && (IsAsciiAlpha(_reading[j]) || IsDigit(_reading[j]) || _reading[j] == L'.' || _reading[j] == L'_' || _reading[j] == L'-')) ++j;
                    cost = 4200;
                } else if (IsKatakana(c0)) {
                    while (j < n && IsKatakana(_reading[j])) ++j;
                    cost = 4800;
                } else if (IsKanji(c0)) {
                    while (j < n && IsKanji(_reading[j])) ++j;
                    cost = 4800;
                } else {
                    id = MappedStatDict::kIdSymbol; cost = 2500; // a single typed symbol
                }
                // One node for the whole run (added at its first character only).
                bool startOfRun = (i == 0) || !SameRunClass(_reading[i - 1], c0);
                if (startOfRun) {
                    AddOwned(i, j - i, _reading.substr(i, j - i), id, id, cost, SRC_RUN);
                    if (j == i + 1) haveLen1 = true;
                }
            }

            // 3. Connectivity fallback: an unknown single character.
            if (!haveLen1) {
                AddOwned(i, 1, _reading.substr(i, 1), MappedStatDict::kIdNoun, MappedStatDict::kIdNoun, 14000, SRC_UNKNOWN);
            }
        }

        // 4. Words from outside the model (user dictionary, learning, curated new words).
        //    A user / learned word must also beat every model homophone of the same span (きょう: 今日 costs 121).
        for (const auto& e : extras) {
            if (e.len == 0 || e.start + e.len > n || e.surface.empty()) continue;
            int cost = e.cost;
            if (e.source == SRC_USER || e.source == SRC_LEARN) {
                int minModel = kInf;
                for (int k : _beginAt[e.start]) {
                    const Node& nd = _nodes[(size_t)k];
                    if (nd.end == e.start + e.len && nd.source == SRC_DICT && nd.wcost < minModel) minModel = nd.wcost;
                }
                if (minModel < kInf) cost = std::min(cost, minModel - (e.source == SRC_USER ? 1500 : 600));
            }
            AddOwned(e.start, e.len, e.surface, e.lid, e.rid, cost, e.source);
        }

        // 5. Sentence-edge penalties, as Mozc's ApplyPrefixSuffixPenalty: an input does not start with a particle
        //    or a dependent verb, and does not end in an incomplete conjugation (やすかった -> 安かった, not やすかっ{非自立}).
        if (edgePenalties && d.HasEdgePenalties()) {
            for (int k : _beginAt[0]) { Node& nd = _nodes[(size_t)k]; nd.wcost += d.PrefixPenalty(nd.lid); }
            for (int k : _endAt[n]) { Node& nd = _nodes[(size_t)k]; nd.wcost += d.SuffixPenalty(nd.rid); }
        }

        Forward();
        Backward();
        return _best < kInf;
    }

    int BestCost() const { return _best; }
    size_t NodeCount() const { return _nodes.size(); }

    // The minimum-cost path, grouped into clauses.
    bool Best(StatResult& out) const {
        out = StatResult();
        if (_best >= kInf || _bestLast < 0) return false;
        std::vector<int> path;
        for (int k = _bestLast; k >= 0; k = _nodes[(size_t)k].prev) path.push_back(k);
        std::reverse(path.begin(), path.end());
        FillResult(path, out);
        out.cost = _best;
        return true;
    }

    // Minimum cost of a complete path that has word boundaries at `start` and `end` and whose words inside
    // [start, end) spell exactly `surface`. kInf when the lattice cannot produce that surface.
    // (ConstrainedCost(...) - BestCost() = how much worse the model thinks that rendering is.)
    int ConstrainedCost(size_t start, size_t end, std::wstring_view surface, StatResult* outPath = nullptr) const {
        const size_t n = _reading.size();
        if (_best >= kInf || start >= end || end > n || surface.empty()) return kInf;
        struct St { uint16_t rid; int32_t cost; int32_t node; int32_t from; }; // from = index into `pool`
        // states keyed by (reading pos - start, surface pos)
        const size_t W = end - start + 1, S = surface.size() + 1;
        if (W * S > 40000) return kInf;
        std::vector<std::vector<int>> cell(W * S);
        std::vector<St> pool;
        pool.reserve(256);
        // seed: every distinct rid ending at `start` (BOS for start == 0)
        if (start == 0) {
            pool.push_back({ 0, 0, -1, -1 });
            cell[0].push_back(0);
        } else {
            for (int k : _endAt[start]) {
                const Node& nd = _nodes[(size_t)k];
                if (nd.fwd >= kInf) continue;
                bool merged = false;
                for (int si : cell[0]) {
                    if (pool[(size_t)si].rid == nd.rid) {
                        if (nd.fwd < pool[(size_t)si].cost) { pool[(size_t)si].cost = nd.fwd; pool[(size_t)si].node = k; }
                        merged = true; break;
                    }
                }
                if (!merged) { cell[0].push_back((int)pool.size()); pool.push_back({ nd.rid, nd.fwd, k, -1 }); }
            }
        }
        for (size_t p = start; p < end; ++p) {
            for (size_t sp = 0; sp < S; ++sp) {
                const std::vector<int>& here = cell[(p - start) * S + sp];
                if (here.empty()) continue;
                for (int k : _beginAt[p]) {
                    const Node& nd = _nodes[(size_t)k];
                    if (nd.end > end || sp + nd.surfLen > surface.size()) continue;
                    if (std::wmemcmp(nd.surf, surface.data() + sp, nd.surfLen) != 0) continue;
                    int bestC = kInf, bestFrom = -1;
                    for (int si : here) {
                        const St& st = pool[(size_t)si];
                        int c = st.cost + ConnAt(st.rid, nd.lid, p, nd.end - nd.start < 2);
                        if (c < bestC) { bestC = c; bestFrom = si; }
                    }
                    if (bestFrom < 0) continue;
                    bestC += nd.wcost;
                    std::vector<int>& dst = cell[(nd.end - start) * S + sp + nd.surfLen];
                    bool merged = false;
                    for (int si : dst) {
                        if (pool[(size_t)si].rid == nd.rid) {
                            if (bestC < pool[(size_t)si].cost) { pool[(size_t)si].cost = bestC; pool[(size_t)si].node = k; pool[(size_t)si].from = bestFrom; }
                            merged = true; break;
                        }
                    }
                    if (!merged) { dst.push_back((int)pool.size()); pool.push_back({ nd.rid, bestC, k, bestFrom }); }
                }
            }
        }
        const std::vector<int>& fin = cell[(end - start) * S + surface.size()];
        int best = kInf, bestState = -1, bestNext = -1;
        for (int si : fin) {
            const St& st = pool[(size_t)si];
            if (end == n) {
                int c = st.cost + _d->Conn(st.rid, 0);
                if (c < best) { best = c; bestState = si; bestNext = -1; }
            } else {
                for (int k : _beginAt[end]) {
                    const Node& nd = _nodes[(size_t)k];
                    if (nd.bwd >= kInf) continue;
                    int c = st.cost + ConnAt(st.rid, nd.lid, end, nd.end - nd.start < 2) + nd.wcost + nd.bwd;
                    if (c < best) { best = c; bestState = si; bestNext = k; }
                }
            }
        }
        if (best >= kInf) return kInf;
        if (outPath) {
            std::vector<int> mid;
            int headNode = -1;
            for (int si = bestState; si >= 0; si = pool[(size_t)si].from) {
                if (pool[(size_t)si].from < 0) { headNode = pool[(size_t)si].node; break; }
                mid.push_back(pool[(size_t)si].node);
            }
            std::vector<int> path;
            for (int k = headNode; k >= 0; k = _nodes[(size_t)k].prev) path.push_back(k);
            std::reverse(path.begin(), path.end());
            for (auto it = mid.rbegin(); it != mid.rend(); ++it) path.push_back(*it);
            for (int k = bestNext; k >= 0; k = NextOnBackward(k)) path.push_back(k);
            FillResult(path, *outPath);
            outPath->cost = best;
        }
        return best;
    }

    // v1.2.7: the connection cost the lattice actually uses (with omitPen / counterVerb), for tests.
    int ConnCost(uint16_t rid, uint16_t lid, size_t pos, bool shortWord) const { return ConnAt(rid, lid, pos, shortWord); }

private:
    // Connection cost from a word ending in `rid` to a word starting with `lid` at reading position `pos`.
    int ConnAt(uint16_t rid, uint16_t lid, size_t pos, bool shortWord = false) const {
        int c = _d->Conn(rid, lid);
        if ((omitPen | counterVerb | omitNN) == 0 || pos >= _reading.size()) return c;
        const bool verb = lid >= 577 && lid <= 856;
        const bool adj = lid >= 2391 && lid <= 2472;
        if (!verb && !adj) {
            if (omitNN && _reading[pos] == L'は') {
                const uint8_t g = _d->GroupOf(rid), h = _d->GroupOf(lid);
                const bool noun = g == MappedStatDict::G_NOUN || g == MappedStatDict::G_SAHEN || g == MappedStatDict::G_PROPER ||
                                  g == MappedStatDict::G_PRONOUN || g == MappedStatDict::G_ADV_NOUN;
                const bool next = h == MappedStatDict::G_NOUN || h == MappedStatDict::G_SAHEN || h == MappedStatDict::G_PREFIX ||
                                  h == MappedStatDict::G_NA_ADJ;
                if (noun && next) c += omitNN;
            }
            return c;
        }
        static constexpr std::wstring_view kParticleKana = L"はがにでとも";
        const size_t pk = kParticleKana.find(_reading[pos]);
        // (not する / 来る: 一任|して -> 一人|して; not a one-kana verb: 週二回|着て; not つ, which follows に read as 二:
        //  ひさしぶりに|つ|間に合わ; not a verb starting with a particle kana: 六時間|はねない)
        if (counterVerb && verb && !shortWord && pos < numEnd.size() && numEnd[pos] &&
            rid >= 2011 && rid <= 2018 && rid != 2012 && !(lid >= 579 && lid <= 638) && pk == std::wstring_view::npos)
            c -= counterVerb;
        if (omitPen && pk != std::wstring_view::npos && ((omitMask >> pk) & 1)) {
            const uint8_t g = _d->GroupOf(rid);
            const bool noun = g == MappedStatDict::G_NOUN || g == MappedStatDict::G_SAHEN || g == MappedStatDict::G_PROPER ||
                              g == MappedStatDict::G_PRONOUN || g == MappedStatDict::G_NOUN_SUFFIX;
            if (noun && !(rid >= 2011 && rid <= 2018)) c += omitPen;
        }
        return c;
    }

    static bool SameRunClass(wchar_t a, wchar_t b) {
        if (IsDigit(a) && IsDigit(b)) return true;
        if ((IsAsciiAlpha(a) || IsDigit(a)) && IsAsciiAlpha(b)) return true;
        if (IsKatakana(a) && a != 0x30FC && IsKatakana(b)) return true;
        if (IsKanji(a) && IsKanji(b)) return true;
        return false;
    }

    void Add(size_t start, size_t len, const wchar_t* surf, uint32_t surfLen, uint16_t lid, uint16_t rid, int cost, uint8_t src) {
        Node nd;
        nd.start = (uint32_t)start; nd.end = (uint32_t)(start + len);
        nd.lid = lid; nd.rid = rid; nd.wcost = cost; nd.surf = surf; nd.surfLen = surfLen; nd.source = src;
        int idx = (int)_nodes.size();
        _nodes.push_back(nd);
        _beginAt[start].push_back(idx);
        _endAt[start + len].push_back(idx);
    }
    void AddOwned(size_t start, size_t len, std::wstring surface, uint16_t lid, uint16_t rid, int cost, uint8_t src) {
        _owned.push_back(std::move(surface));
        const std::wstring& s = _owned.back();
        Add(start, len, s.data(), (uint32_t)s.size(), lid, rid, cost, src);
    }

    void Forward() {
        const size_t n = _reading.size();
        struct End { uint16_t rid; int32_t cost; int32_t node; };
        struct LidBest { uint16_t lid; bool sh; int32_t cost; int32_t node; };
        std::vector<End> ends;
        std::vector<LidBest> lidCache;
        auto collectEnds = [&](size_t pos) {
            ends.clear();
            if (pos == 0) { ends.push_back({ 0, 0, -1 }); return; }
            for (int k : _endAt[pos]) {
                const Node& nd = _nodes[(size_t)k];
                if (nd.fwd >= kInf) continue;
                bool merged = false;
                for (auto& e : ends) {
                    if (e.rid == nd.rid) { if (nd.fwd < e.cost) { e.cost = nd.fwd; e.node = k; } merged = true; break; }
                }
                if (!merged) ends.push_back({ nd.rid, nd.fwd, k });
            }
        };
        for (size_t pos = 0; pos < n; ++pos) {
            if (_beginAt[pos].empty()) continue;
            collectEnds(pos);
            if (ends.empty()) continue;
            lidCache.clear();
            for (int k : _beginAt[pos]) {
                Node& nd = _nodes[(size_t)k];
                const LidBest* hit = nullptr;
                const bool sh = nd.end - nd.start < 2;
                for (const auto& lc : lidCache) if (lc.lid == nd.lid && lc.sh == sh) { hit = &lc; break; }
                if (!hit) {
                    int bc = kInf, bn = -1;
                    for (const auto& e : ends) {
                        int c = e.cost + ConnAt(e.rid, nd.lid, pos, sh);
                        if (c < bc) { bc = c; bn = e.node; }
                    }
                    lidCache.push_back({ nd.lid, sh, bc, bn });
                    hit = &lidCache.back();
                }
                if (hit->cost >= kInf) continue;
                nd.fwd = hit->cost + nd.wcost;
                nd.prev = hit->node;
            }
        }
        collectEnds(n);
        _best = kInf; _bestLast = -1;
        for (const auto& e : ends) {
            int c = e.cost + _d->Conn(e.rid, 0);
            if (c < _best) { _best = c; _bestLast = e.node; }
        }
    }

    void Backward() {
        const size_t n = _reading.size();
        struct Beg { uint16_t lid; bool sh; int32_t cost; }; // cost = wcost + bwd of the cheapest node with this lid
        struct RidBest { uint16_t rid; int32_t cost; };
        std::vector<Beg> begs;
        std::vector<RidBest> ridCache;
        for (size_t pos = n; pos > 0; --pos) {
            // nodes ending at pos
            if (_endAt[pos].empty()) continue;
            begs.clear();
            if (pos < n) {
                for (int k : _beginAt[pos]) {
                    const Node& nd = _nodes[(size_t)k];
                    if (nd.bwd >= kInf) continue;
                    int c = nd.wcost + nd.bwd;
                    bool merged = false;
                    const bool sh = nd.end - nd.start < 2;
                    for (auto& b : begs) if (b.lid == nd.lid && b.sh == sh) { if (c < b.cost) b.cost = c; merged = true; break; }
                    if (!merged) begs.push_back({ nd.lid, sh, c });
                }
            }
            ridCache.clear();
            for (int k : _endAt[pos]) {
                Node& nd = _nodes[(size_t)k];
                const RidBest* hit = nullptr;
                for (const auto& rc : ridCache) if (rc.rid == nd.rid) { hit = &rc; break; }
                if (!hit) {
                    int bc = kInf;
                    if (pos == n) bc = _d->Conn(nd.rid, 0);
                    else for (const auto& b : begs) { int c = ConnAt(nd.rid, b.lid, pos, b.sh) + b.cost; if (c < bc) bc = c; }
                    ridCache.push_back({ nd.rid, bc });
                    hit = &ridCache.back();
                }
                nd.bwd = hit->cost;
            }
        }
    }

    // The node that follows `k` on k's cheapest continuation to EOS (-1 at the end).
    int NextOnBackward(int k) const {
        const Node& nd = _nodes[(size_t)k];
        if (nd.end >= _reading.size()) return -1;
        int best = kInf, bestK = -1;
        for (int m : _beginAt[nd.end]) {
            const Node& x = _nodes[(size_t)m];
            if (x.bwd >= kInf) continue;
            int c = ConnAt(nd.rid, x.lid, nd.end, x.end - x.start < 2) + x.wcost + x.bwd;
            if (c < best) { best = c; bestK = m; }
        }
        return bestK;
    }

    void FillResult(const std::vector<int>& path, StatResult& out) const {
        out.words.clear();
        out.segments.clear();
        for (size_t pi = 0; pi < path.size(); ++pi) {
            const Node& nd = _nodes[(size_t)path[pi]];
            StatWord w;
            w.start = nd.start; w.end = nd.end;
            w.surface.assign(nd.surf, nd.surfLen);
            w.lid = nd.lid; w.rid = nd.rid; w.wcost = nd.wcost; w.source = nd.source;
            bool boundary = pi == 0 || _d->IsBoundary(_nodes[(size_t)path[pi - 1]].rid, nd.lid);
            if (boundary) {
                StatSegment s;
                s.start = nd.start; s.end = nd.end; s.firstWord = out.words.size(); s.wordCount = 0;
                out.segments.push_back(std::move(s));
            }
            StatSegment& seg = out.segments.back();
            seg.end = nd.end;
            seg.surface += w.surface;
            ++seg.wordCount;
            if (nd.source == SRC_USER || nd.source == SRC_LEARN) seg.hasUserWord = true;
            out.words.push_back(std::move(w));
        }
        for (auto& s : out.segments) s.reading = _reading.substr(s.start, s.end - s.start);
    }

    const MappedStatDict* _d = nullptr;
    std::wstring _reading;
    std::vector<Node> _nodes;
    std::vector<std::vector<int>> _beginAt, _endAt;
    std::deque<std::wstring> _owned; // surfaces of nodes that do not point into the mapped model
    int _best = kInf;
    int _bestLast = -1;
};
