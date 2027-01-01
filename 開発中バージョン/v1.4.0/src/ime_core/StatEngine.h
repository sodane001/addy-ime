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
#include <queue>
#include <set>
#include <tuple>
#include <unordered_set>
#include <vector>
#include "Prior.h"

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
    static constexpr uint16_t kIdPerson = 1921, kIdPersonLast = 1923;  // 名詞,固有名詞,人名: 一般, 名, 姓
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
    uint16_t fl = 0; // v1.2.10: StatLattice::Node::fl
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
    enum : uint8_t { SRC_DICT = 0, SRC_USER = 1, SRC_LEARN = 2, SRC_EXTRA = 3, SRC_UNKNOWN = 4, SRC_RUN = 5, SRC_VOCAB = 6 };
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
    // v1.2.8 (seg128): a content word right after a noun whose reading starts with a particle (連休|歯医者, 消費税|刃物,
    //  キャップ|トラベル, 手洗い|当該) costs absorbPen more - but only where that particle can really be read there: a
    //  content word of absorbMinLen kana or more starts right after it (連休は|医者, 消費税は|物, キャップと|ラベル). Without
    //  that word the reading has no particle to lose (午後|半休: no word starts with ん; 本日|発送: none with っ).
    //  absorbMask: bit k = kAbsorbParticles[k] (Dictionary::StatDecode turns on は only: と / も cost more than they gained);
    //  absorbPrev / absorbNext: MappedStatDict groups (bit = group) of the noun before and of the word that absorbs the particle.
    int absorbPen = 0;
    int absorbMask = 0;
    uint32_t absorbPrev = 0, absorbNext = 0;
    int absorbMinLen = 2;
    // v1.2.9 (seg129 bit 2): a prefix for numerals (接頭詞,数接続: 約, 第, 計) directly before a word that is no numeral
    // costs numPrefixPen more (一週間|は|約|初雪 for いっしゅうかんはやくはつゆき). 0 = off.
    int numPrefixPen = 0;
    static constexpr std::wstring_view kAbsorbParticles[] = { L"は", L"が", L"を", L"に", L"で", L"と", L"も", L"や", L"へ", L"から", L"まで", L"より" };
    // v1.2.8 (pref128): word priors on the model's own tokens (all 0 = off; see WordPrior).
    // Proper nouns: Mozc's costs come from web / news text, where rare place and company names stand for themselves;
    // in everyday sentences the same readings are common words (かった|店 -> 刈田店, どこも -> ドコモ, さんわ -> 三和).
    //  properPen[c]: added to proper nouns (c = 0 名詞,固有名詞,一般 / 1 人名 / 2 地域 / 3 組織) whose model cost is at
    //    least properMinCost (famous names such as 京都 821, 長崎 2007 keep theirs).
    int properPen[4] = {0, 0, 0, 0};
    int properMinCost = 0;
    //  properRelief: no penalty for a person's name when the reading goes on with a name suffix (佐藤|さん, 花屋|さん,
    //    田中|さま; not 氏: し is too ambiguous - 森|氏 for も|利子).
    bool properRelief = false;
    //  properMinLen: shorter spellings keep their cost (英 / 米 / 日 in 英作文, 米軍: abbreviations inside compounds).
    //  properTwin: bit c = class c is penalised only where the same spelling is also a common word at this reading
    //    (月末 as a surname next to the noun 月末, 森 next to 森).
    size_t properMinLen = 0;
    int properTwin = 0;
    //  properFamous: subtracted from a surname in Kanji whose model cost is below properFamousMax (佐藤 2678, 鈴木 2672):
    //    the model's connections into 人名 are dear (の|佐藤 +2378 against の|砂糖 +401), so 営業部の佐藤まで,
    //    お電話した佐藤です come out as 砂糖.
    int properFamous = 0;
    int properFamousMax = 0;
    // Honorific お / ご (the reading of these tokens starts with お / ご):
    //  honorVerbPen: a verb's 連用形, a conjunction or a particle that itself starts with お (及び / および) directly
    //    before です / ください / になる: only the honorific お + 連用形 stands there (課長がお呼びです, お呼びください),
    //    so the お is the prefix.
    //  honorKanjiPen: a prefix compound spelt with 御 where the reading has ご (御指摘, 御意見: 接頭詞 御): ご指摘.
    //  honorKanaPen: a prefix compound お / ご + Katakana (おクルマ): the noun in its usual spelling (お|車).
    int honorVerbPen = 0;
    int honorKanjiPen = 0;
    int honorKanaPen = 0;
    // v1.2.8 (vocab128): the cost of a curated everyday word (SRC_VOCAB extra, see VocabCost) that spans reading
    // [s, t): vocabMargin below the cheapest path of two or more model words over exactly [s, t) (研修|書 for
    // けんしゅうしょ, ご|要件 for ごようけん), at most vocabMax (a nonsense split may cost far more), at least vocabMin,
    // and never below a common model word of the same reading (cost < vocabOrd, not a proper noun) + vocabKeep: the
    // list adds words, it does not push out the ones the model already ranks (香辛料 stays before 更新料).
    // Nor below a path that reads the span as a predicate or across a particle (合わせ|ず for 合わせ酢, いれ|ば for
    // 入れ歯, 赤|や黄色 for 焼き色) + vocabPredKeep when that path is the cheapest split or within vocabPredSlack of
    // it: such a reading recurs in sentences (目を合わせずに).
    int vocabMargin = 0, vocabMax = 0, vocabMin = 0, vocabKeep = 0, vocabOrd = 0, vocabPredKeep = 0, vocabPredSlack = 0;
    int vocabMargin131 = 0, vocabMax131 = 0, vocabMin131 = 0; // v1.3.1 (vocab131): the same for the words of Vocab131.inc (their extra has cost -1)
    int dictMargin131 = 0, dictMax131 = 6000, dictMin131 = 3500; // v1.3.1: the same for the dictionary words (rid 2)
    bool phrase131 = false; int phraseSlack131 = 0, phraseCap131 = 0, nameCap131 = 0; // v1.3.1: a dependent verb at the front (い|た|...) and よう / そう at the end make a phrase as well; Node::like when the phrase costs no more than the cheapest split + slack
    int vocabCare131 = 1000; // v1.3.1: how much more than the cheapest split a word costs that is read like an everyday expression (rid 1 in Vocab131.inc)
    // v1.2.9 (prior129): everyday word priors (Prior.h), their delta scaled by priorScale percent (0 = off).
    int priorScale = 0;
    //  priorStartOnly: only where the reading before the span ends in a particle's kana or punctuation (or the input
    //  starts there), so not as the second element of a compound (凍結防止, 牛乳生産).
    bool priorStartOnly = false;
    // v1.2.10 (ADDY_TUNE seg1210, bits; 0 = as v1.2.9): word-boundary rules, see Seg1210.h. segHeadPen / segTailPen: the
    // extra connection cost of a flagged node (Node::fl); segHeadMin: only nouns that cost at least this much are flagged.
    int seg1210 = 0;
    int segHeadPen = 2500, segHeadMin = 4700, segTailPen = 2000, segPairBonus = 0, segPairBonus0 = 0, segPairMask = 0, segHomeCap = 4700;
    bool (*isBuzzword)(std::wstring_view) = nullptr;                   // a reading that is a buzzword as a whole clause

    // v1.2.11: the part of speech the text before the reading ends with (0 = the beginning of a sentence).
    uint16_t leftRid = 0;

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
        uint16_t fl = 0;     // v1.2.10: kFlHead ... (Seg1210.h)
        uint8_t like = 0;    // v1.3.1: a word of Vocab131.inc that is read like an ordinary phrase: 1 = within a sentence (と|都合 for 突合, い|た|バッグ for 痛バッグ), 2 = also when typed alone (野獣|は for 野獣派), 4 = like an ordinary word of the model (国選 for 黒閃)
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
                std::pair<const AddyPrior::Entry*, const AddyPrior::Entry*> pri{ nullptr, nullptr };
                if (priorScale && cnt && len >= 2 &&
                    (!priorStartOnly || i == 0 || std::wstring_view(L"のはがをにでともへや、。！？").find(_reading[i - 1]) != std::wstring_view::npos))
                    pri = AddyPrior::Find(std::wstring_view(_reading).substr(i, len));
                for (uint32_t k = 0; k < cnt; ++k) {
                    std::wstring_view sv = d.Surface(toks[k]);
                    if (sv.empty()) continue;
                    if (len == 1 && (c0 == L'！' || c0 == L'？')) {
                        AddOwned(i, 1, std::wstring(1, c0), toks[k].lid, toks[k].rid, toks[k].cost, SRC_DICT);
                    } else {
                        bool twin = false; // the same spelling is also a common word here (森, 月末, 花屋)
                        if (properTwin && toks[k].lid >= 1920 && toks[k].lid <= 1929)
                            for (uint32_t j = 0; j < cnt && !twin; ++j)
                                twin = (toks[j].lid < 1920 || toks[j].lid > 1929) && d.Surface(toks[j]) == sv;
                        int prior = WordPrior(i, len, toks[k].lid, toks[k].cost, sv, twin);
                        for (const AddyPrior::Entry* pe = pri.first; pe != pri.second; ++pe)
                            if (pe->surface == sv) { prior += pe->delta * priorScale / 100; break; }
                        Add(i, len, sv.data(), (uint32_t)sv.size(), toks[k].lid, toks[k].rid, toks[k].cost + prior, SRC_DICT);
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
        _listed.clear();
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
            uint8_t like = 0;
            if (e.source == SRC_VOCAB && e.cost <= 0) { // (v1.2.11: a misread word brings its cost, Misread.h)
                cost = VocabCost(e, &like);
                if (cost >= kInf) { // the model has the word itself (木村拓哉)
                    if (e.cost == -1) for (int k : _beginAt[e.start]) {
                        const Node& nd = _nodes[(size_t)k];
                        if (nd.end == e.start + e.len && nd.surfLen == e.surface.size() && std::wmemcmp(nd.surf, e.surface.data(), nd.surfLen) == 0) { _listed.push_back(k); break; }
                    }
                    continue;
                }
            }
            AddOwned(e.start, e.len, e.surface, e.lid, e.source == SRC_VOCAB && (e.rid <= 2 || (e.rid == 4 && e.cost == -1)) ? e.lid : e.rid, cost, e.source);
            _nodes.back().like = like;
            if (e.source == SRC_VOCAB && e.cost == -1) _listed.push_back((int)_nodes.size() - 1);
        }
        std::sort(_listed.begin(), _listed.end(), [&](int a, int b) { const Node& x = _nodes[(size_t)a]; const Node& y = _nodes[(size_t)b]; return x.start != y.start ? x.start < y.start : x.end != y.end ? x.end > y.end : a < b; });

        // 5. Sentence-edge penalties, as Mozc's ApplyPrefixSuffixPenalty: an input does not start with a particle
        //    or a dependent verb, and does not end in an incomplete conjugation (やすかった -> 安かった, not やすかっ{非自立}).
        if (edgePenalties && d.HasEdgePenalties()) {
            if (!leftRid) for (int k : _beginAt[0]) { Node& nd = _nodes[(size_t)k]; nd.wcost += d.PrefixPenalty(nd.lid); }
            for (int k : _endAt[n]) { Node& nd = _nodes[(size_t)k]; nd.wcost += d.SuffixPenalty(nd.rid); }
        }

        // 6. v1.2.8 (seg128): where a particle can be read (see absorbPen).
        _absorbAt.clear();
        if (absorbPen && absorbMask) {
            _absorbAt.assign(n + 1, 0);
            for (size_t pos = 1; pos + 1 < n; ++pos) {
                for (size_t k = 0; k < sizeof(kAbsorbParticles) / sizeof(kAbsorbParticles[0]); ++k) {
                    if (!((absorbMask >> k) & 1)) continue;
                    const std::wstring_view p = kAbsorbParticles[k];
                    if (pos + p.size() >= n || _reading.compare(pos, p.size(), p.data(), p.size()) != 0) continue;
                    bool word = false;
                    for (int m : _beginAt[pos + p.size()]) {
                        const Node& nd = _nodes[(size_t)m];
                        if ((nd.source != SRC_DICT && nd.source != SRC_VOCAB) || nd.end - nd.start < (uint32_t)absorbMinLen) continue;
                        const uint8_t g = d.GroupOf(nd.lid);
                        if (g == MappedStatDict::G_NOUN || g == MappedStatDict::G_SAHEN || g == MappedStatDict::G_VERB ||
                            g == MappedStatDict::G_ADJ || g == MappedStatDict::G_NA_ADJ || g == MappedStatDict::G_PRONOUN ||
                            g == MappedStatDict::G_ADV_NOUN || g == MappedStatDict::G_ADVERB || g == MappedStatDict::G_PROPER) {
                            word = true; break;
                        }
                    }
                    if (word) { _absorbAt[pos] = 1; break; }
                }
            }
        }

        // 7. v1.2.9 (numPrefixPen): positions where a numeral can start (a number word, or a word spelt with a numeral
        //    Kanji / 半 / 数 / 何 / 両 first: 約|半日, 約|数分, 第|一). A numeral prefix before any other position costs more.
        _numStart.clear();
        if (numPrefixPen) {
            _numStart.assign(n + 1, 0);
            for (size_t pos = 0; pos < n; ++pos) {
                if (IsDigit(_reading[pos])) { _numStart[pos] = 1; continue; }
                for (int m : _beginAt[pos]) {
                    const Node& nd = _nodes[(size_t)m];
                    if (d.GroupOf(nd.lid) == MappedStatDict::G_NUMBER ||
                        (nd.surfLen && std::wstring_view(L"〇一二三四五六七八九十百千万億半数何両幾").find(nd.surf[0]) != std::wstring_view::npos)) {
                        _numStart[pos] = 1; break;
                    }
                }
            }
        }

        if (seg1210) ApplySeg1210(); // 8. v1.2.10 (Seg1210.h)
        if ((seg1210 & 64) && segPairBonus) DecodePairs1210();
        else Forward();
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
        struct St { uint16_t rid; int32_t cost; int32_t node; int32_t from; uint16_t fl = 0; }; // from = index into `pool`
        // states keyed by (reading pos - start, surface pos)
        const size_t W = end - start + 1, S = surface.size() + 1;
        if (W * S > 40000) return kInf;
        std::vector<std::vector<int>> cell(W * S);
        std::vector<St> pool;
        pool.reserve(256);
        // seed: every distinct rid ending at `start` (BOS for start == 0)
        if (start == 0) {
            pool.push_back({ leftRid, 0, -1, -1 });
            cell[0].push_back(0);
        } else {
            for (int k : _endAt[start]) {
                const Node& nd = _nodes[(size_t)k];
                if (nd.fwd >= kInf) continue;
                bool merged = false;
                for (int si : cell[0]) {
                    if (pool[(size_t)si].rid == nd.rid && pool[(size_t)si].fl == nd.fl) {
                        if (nd.fwd < pool[(size_t)si].cost) { pool[(size_t)si].cost = nd.fwd; pool[(size_t)si].node = k; }
                        merged = true; break;
                    }
                }
                if (!merged) { cell[0].push_back((int)pool.size()); pool.push_back({ nd.rid, nd.fwd, k, -1, nd.fl }); }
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
                        int c = st.cost + ConnAt(st.rid, nd.lid, p, nd.end - nd.start < 2, st.fl, nd.fl);
                        if (c < bestC) { bestC = c; bestFrom = si; }
                    }
                    if (bestFrom < 0) continue;
                    bestC += nd.wcost;
                    std::vector<int>& dst = cell[(nd.end - start) * S + sp + nd.surfLen];
                    bool merged = false;
                    for (int si : dst) {
                        if (pool[(size_t)si].rid == nd.rid && pool[(size_t)si].fl == nd.fl) {
                            if (bestC < pool[(size_t)si].cost) { pool[(size_t)si].cost = bestC; pool[(size_t)si].node = k; pool[(size_t)si].from = bestFrom; }
                            merged = true; break;
                        }
                    }
                    if (!merged) { dst.push_back((int)pool.size()); pool.push_back({ nd.rid, bestC, k, bestFrom, nd.fl }); }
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
                    int c = st.cost + ConnAt(st.rid, nd.lid, end, nd.end - nd.start < 2, st.fl, nd.fl) + nd.wcost + nd.bwd;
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

    // v1.2.10: the cheapest `maxPaths` different texts of the whole reading, each on its cheapest path, up to `maxMargin`
    // above the best one, cheapest first. (Best-first search; the backward costs are exact, so every path it completes is
    // the next cheapest.)
    struct RankedPath { std::wstring text; int cost = 0; std::vector<int> nodes; };
    void Ranked(size_t maxPaths, int maxMargin, std::vector<RankedPath>& out) const {
        out.clear();
        if (_best >= kInf) return;
        const size_t n = _reading.size();
        struct State { int32_t total, cost; int node, from; uint64_t text; }; // text: a hash of the spelling so far
        std::vector<State> pool;
        pool.reserve(1024);
        auto later = [&](int a, int b) { return pool[(size_t)a].total != pool[(size_t)b].total ? pool[(size_t)a].total > pool[(size_t)b].total : a > b; };
        std::priority_queue<int, std::vector<int>, decltype(later)> open(later);
        std::unordered_set<uint64_t> seen; // (position, part of speech, spelling)
        std::vector<uint64_t> done;
        auto expand = [&](int from, int cost, uint16_t rid, uint16_t fl, size_t pos, uint64_t text) {
            for (int k : _beginAt[pos]) {
                const Node& nd = _nodes[(size_t)k];
                if (nd.bwd >= kInf) continue;
                const int c = cost + ConnAt(rid, nd.lid, pos, nd.end - nd.start < 2, fl, nd.fl) + nd.wcost;
                if (c + nd.bwd - _best > maxMargin) continue;
                uint64_t h = text;
                for (size_t i = 0; i < nd.surfLen; ++i) { h = (h ^ (uint16_t)nd.surf[i]) * 0x9E3779B97F4A7C15ull; h ^= h >> 32; }
                pool.push_back({ c + nd.bwd, c, k, from, h });
                open.push((int)pool.size() - 1);
            }
        };
        expand(-1, 0, leftRid, 0, 0, 1469598103934665603ull);
        for (size_t pops = 0; !open.empty() && out.size() < maxPaths && pops < 20000; ++pops) {
            const int x = open.top();
            open.pop();
            const State st = pool[(size_t)x];
            const Node& nd = _nodes[(size_t)st.node];
            if (nd.end == n) {
                if (std::find(done.begin(), done.end(), st.text) != done.end()) continue;
                done.push_back(st.text);
                RankedPath r;
                r.cost = st.total;
                for (int k = x; k >= 0; k = pool[(size_t)k].from) r.nodes.push_back(pool[(size_t)k].node);
                std::reverse(r.nodes.begin(), r.nodes.end());
                for (int k : r.nodes) r.text.append(_nodes[(size_t)k].surf, _nodes[(size_t)k].surfLen);
                out.push_back(std::move(r));
            } else if (seen.insert((st.text ^ ((uint64_t)nd.end << 32 | (uint64_t)nd.fl << 16 | nd.rid)) * 0xFF51AFD7ED558CCDull).second) {
                expand(x, st.cost, nd.rid, nd.fl, nd.end, st.text);
            }
        }
    }
    // v1.3.1 (ADDY_TUNE swap131): `p` with one word changed for another one of the same reading (親権 for 真剣, 移乗 for 以上). Ranked() leaves them
    // out where the everyday word is so much cheaper that forty other sentences come first. may(lid, reading, spelling) = is the word worth
    // a try; at most `each` for a word, the cheapest first, up to `maxMargin` above the best path. New texts only.
    template <class F> void Swaps(const RankedPath& p, int maxMargin, size_t each, F may, std::vector<RankedPath>& out) const {
        const std::wstring_view rd(_reading);
        std::vector<std::pair<int, int>> alt; // (cost, node)
        for (size_t q = 0; q < p.nodes.size(); ++q) {
            const Node& a = _nodes[(size_t)p.nodes[q]];
            const Node* l = q ? &_nodes[(size_t)p.nodes[q - 1]] : nullptr;
            const Node* r = q + 1 < p.nodes.size() ? &_nodes[(size_t)p.nodes[q + 1]] : nullptr;
            const auto around = [&](const Node& x) {
                return x.wcost + ConnAt(l ? l->rid : leftRid, x.lid, x.start, x.end - x.start < 2, l ? l->fl : (uint16_t)0, x.fl) +
                       (r ? ConnAt(x.rid, r->lid, r->start, r->end - r->start < 2, x.fl, r->fl) : x.bwd);
            };
            if (!may(a.lid, rd.substr(a.start, a.end - a.start), std::wstring_view(a.surf, a.surfLen))) continue;
            const int base = around(a);
            alt.clear();
            for (int k : _beginAt[a.start]) {
                const Node& b = _nodes[(size_t)k];
                if (b.end != a.end || b.bwd >= kInf || (b.surfLen == a.surfLen && std::wmemcmp(b.surf, a.surf, a.surfLen) == 0)) continue;
                const int c = around(b) - base;
                if (p.cost + c - _best > maxMargin || !may(b.lid, rd.substr(b.start, b.end - b.start), std::wstring_view(b.surf, b.surfLen))) continue;
                alt.emplace_back(c, k);
            }
            std::sort(alt.begin(), alt.end());
            size_t n = 0;
            for (const auto& x : alt) {
                if (n >= each) break;
                RankedPath y;
                y.nodes = p.nodes;
                y.nodes[q] = x.second;
                y.cost = p.cost + x.first;
                for (int k : y.nodes) y.text.append(_nodes[(size_t)k].surf, _nodes[(size_t)k].surfLen);
                bool known = false;
                for (const auto& o : out) if (o.text == y.text) { known = true; break; }
                if (known) continue;
                out.push_back(std::move(y));
                ++n;
            }
        }
    }
    void Take(const RankedPath& p, StatResult& out) const { FillResult(p.nodes, out); out.cost = p.cost; }
    // v1.2.10: the words of a path, (reading, spelling).
    std::vector<std::pair<std::wstring, std::wstring>> PathWords(const RankedPath& p) const {
        std::vector<std::pair<std::wstring, std::wstring>> v;
        for (int k : p.nodes) {
            const Node& nd = _nodes[(size_t)k];
            v.emplace_back(_reading.substr(nd.start, nd.end - nd.start), std::wstring(nd.surf, nd.surfLen));
        }
        return v;
    }

    // ... and with their node (its number in the lattice) and part of speech: f(node, reading, spelling, lid).
    template <class F> void EachWord(const RankedPath& p, F f) const {
        const std::wstring_view r(_reading);
        for (int k : p.nodes) {
            const Node& nd = _nodes[(size_t)k];
            f(k, r.substr(nd.start, nd.end - nd.start), std::wstring_view(nd.surf, nd.surfLen), nd.lid, nd.rid);
        }
    }

    size_t StartOf(int node) const { return _nodes[(size_t)node].start; }
    uint8_t LikePhrase(int node) const { return _nodes[(size_t)node].like; } // v1.3.1 (Node::like)
    // The words of Vocab131.inc that stand in the text of `p`, however its nodes cut it (夏油|傑 for 夏油傑: Ranked() keeps the cheapest cut of a
    // text); from the left, the longest first: f(node, reading, spelling).
    template <class F> void EachListed(const RankedPath& p, F f) const {
        if (_listed.empty()) return;
        std::vector<int> at(_reading.size() + 1, -1); // where in the text the word that begins at a position of the reading begins
        int t = 0;
        for (int k : p.nodes) { at[_nodes[(size_t)k].start] = t; t += (int)_nodes[(size_t)k].surfLen; }
        at[_reading.size()] = t;
        ListedAt(at, p.text, f);
    }
    template <class F> void EachListed(const std::vector<StatWord>& words, F f) const {
        if (_listed.empty()) return;
        std::vector<int> at(_reading.size() + 1, -1);
        std::wstring text;
        for (const auto& w : words) {
            if (w.end > _reading.size()) return;
            at[w.start] = (int)text.size();
            text += w.surface;
            at[w.end] = (int)text.size();
        }
        ListedAt(at, text, f);
    }
    template <class F> void ListedAt(const std::vector<int>& at, const std::wstring& text, F f) const {
        const std::wstring_view r(_reading);
        size_t until = 0;
        for (int k : _listed) {
            const Node& x = _nodes[(size_t)k];
            if (x.start < until || at[x.start] < 0 || at[x.end] < 0 || (uint32_t)(at[x.end] - at[x.start]) != x.surfLen ||
                std::wmemcmp(text.data() + at[x.start], x.surf, x.surfLen) != 0) continue;
            f(k, r.substr(x.start, x.end - x.start), std::wstring_view(x.surf, x.surfLen));
            until = x.end;
        }
    }

    // v1.2.7: the connection cost the lattice actually uses (with omitPen / counterVerb), for tests.
    int ConnCost(uint16_t rid, uint16_t lid, size_t pos, bool shortWord, uint16_t pf = 0, uint16_t nf = 0) const { return ConnAt(rid, lid, pos, shortWord, pf, nf); }

    static bool RenyouVerb(uint16_t lid) { return IsRenyouVerb(lid); }
    static bool GodanVerb(uint16_t lid) { return lid >= 720 && lid <= 847; } // 動詞,自立 五段 / 四段 (id.def)

private:
    // Connection cost from a word ending in `rid` to a word starting with `lid` at reading position `pos`.
    // (v1.2.10: pf / nf = Node::fl of the word before / after, see Seg1210.h.)
    int ConnAt(uint16_t rid, uint16_t lid, size_t pos, bool shortWord = false, uint16_t pf = 0, uint16_t nf = 0) const {
        int c = _d->Conn(rid, lid);
        if (seg1210) {
            if ((seg1210 & 2) && lid == 1871 && rid >= 1909 && rid <= 1918) c = std::min(c, segHomeCap); // 結局|家で, 休日|家に: the corpus has no such pair
            if (pf | nf) c += FlagPen(rid, lid, pf, nf);
        }
        if (pos < _absorbAt.size() && _absorbAt[pos] && ((absorbPrev >> _d->GroupOf(rid)) & 1) &&
            ((absorbNext >> _d->GroupOf(lid)) & 1) && !(rid >= 2011 && rid <= 2018))
            c += absorbPen;
        if (numPrefixPen && rid == 2639 && pos < _numStart.size() && !_numStart[pos])
            c += numPrefixPen;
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

    int FlagPen(uint16_t rid, uint16_t lid, uint16_t pf, uint16_t nf) const; // v1.2.10 (Seg1210.h)
    void ApplySeg1210();                                                   // v1.2.10 (Seg1210.h)
    std::vector<int> _pathEnd, _pathBeg;                                   // v1.2.10: the path without pairs, its node ending / starting at each position
    bool ApplyPairs1210();                                                 // v1.2.10 (Seg1210.h)
    void DecodePairs1210();                                                // v1.2.10 (Seg1210.h)
    static bool Universal1210(std::wstring_view br, wchar_t klass);         // v1.2.10 (Seg1210.h)
    static bool Formal1210(std::wstring_view r);                           // v1.2.10 (Seg1210.h)

    // v1.2.8 (pref128): the cost added to the model token `sv` (lid, cost) at reading [i, i + len); see properPen ...
    // honorKanaPen above. `twin` = the same spelling is also a common word at this reading (for properTwin).
    int WordPrior(size_t i, size_t len, uint16_t lid, int cost, std::wstring_view sv, bool twin) const {
        int d = 0;
        if (lid >= 1920 && lid <= 1929 && sv.size() >= properMinLen) {
            const int c = lid == 1920 ? 0 : (lid <= 1923 ? 1 : (lid <= 1928 ? 2 : 3));
            bool keep = (properTwin >> c & 1) && !twin;
            if (c == 1 && properRelief) {
                static constexpr std::wstring_view kSuffix[] = {L"さん", L"さま", L"くん", L"ちゃん", L"せんせい", L"どの"};
                const std::wstring_view rest = std::wstring_view(_reading).substr(i + len);
                for (auto s : kSuffix) if (rest.size() >= s.size() && rest.compare(0, s.size(), s) == 0) { keep = true; break; }
            }
            if (!keep && cost >= properMinCost) d += properPen[c];
            if (properFamous && lid == 1923 && cost < properFamousMax) {
                bool kanji = true;
                for (wchar_t ch : sv) kanji = kanji && IsKanji(ch);
                if (kanji) d -= properFamous;
            }
        }
        if (len >= 2 && (_reading[i] == L'お' || _reading[i] == L'ご')) {
            if (honorVerbPen && _reading[i] == L'お' &&
                (IsRenyouVerb(lid) || _d->GroupOf(lid) == MappedStatDict::G_CONJ || _d->GroupOf(lid) == MappedStatDict::G_PARTICLE)) {
                static constexpr std::wstring_view kNext[] = {L"です", L"でし", L"くださ", L"になり", L"になる", L"になっ", L"になれ"};
                const std::wstring_view rest = std::wstring_view(_reading).substr(i + len);
                for (auto s : kNext) if (rest.size() >= s.size() && rest.compare(0, s.size(), s) == 0) { d += honorVerbPen; break; }
            }
            // (接頭詞 御 = lid 2599 / 2620; lexicalised 御殿, 御所, 御朱印 are nouns and keep their spelling)
            if (honorKanjiPen && _reading[i] == L'ご' && (lid == 2599 || lid == 2620) && sv.size() >= 2 && sv[0] == L'御')
                d += honorKanjiPen;
            if (honorKanaPen && (lid == 2597 || lid == 2601 || lid == 2602) && sv.size() >= 2 &&
                (sv[0] == L'お' || sv[0] == L'ご') && IsKatakana(sv[1]) && sv[1] != 0x30FC)
                d += honorKanaPen;
        }
        return d;
    }

    // v1.2.8 (vocab128): the cost of the curated word `e` (see vocabMargin), kInf = not needed (the model has the
    // same word with the same part of speech at least as cheap).
    int VocabCost(const StatExtraWord& e, uint8_t* like = nullptr) const {
        const size_t s = e.start, t = e.start + e.len;
        int same = kInf, sameWord = kInf;
        for (int k : _beginAt[s]) {
            const Node& nd = _nodes[(size_t)k];
            if (nd.end != t || nd.source != SRC_DICT) continue;
            if (nd.surfLen == e.surface.size() && std::wmemcmp(nd.surf, e.surface.data(), nd.surfLen) == 0) {
                if (nd.lid == e.lid && nd.wcost < sameWord) sameWord = nd.wcost;
                continue;
            }
            if (nd.lid >= 1920 && nd.lid <= 1929) continue; // a proper noun is no common word of this reading
            if (nd.wcost < vocabOrd && nd.wcost < same) same = nd.wcost;
        }
        const bool more = e.cost < 0;
        if (more && e.rid == 4) same = kInf; // (a name chosen by hand: the other word of this reading is a rare one)
        const bool dict = more && e.rid == 2;
        int c = dict ? dictMax131 : more ? vocabMax131 : vocabMax;
        int pred = kInf, tail = kInf;
        const int split = SpanSplitCost(s, t, &pred, more && phrase131, &tail);
        if (like && more) {
            const int cap = nameCap131 && e.lid >= 1921 && e.lid <= 1923 ? nameCap131 : phraseCap131; // (the name of a person: only what reads very much like a phrase)
            const int most = std::min(split + phraseSlack131, cap ? cap * (int)(t - s) : kInf - 1);
            *like = (uint8_t)((split < kInf ? (pred <= most ? 1 : 0) | (tail <= most ? 2 : 0) : 0) | (same < kInf ? 4 : 0));
            if (e.rid == 4) *like &= 1; // (chosen by hand: typed alone, it is that name)
        }
        if (split < kInf) c = std::min(c, split - (dict ? dictMargin131 : more ? vocabMargin131 : vocabMargin));
        c = std::max(c, dict ? dictMin131 : more ? vocabMin131 : vocabMin);
        if (more && e.rid == 1) c = split < kInf ? split + vocabCare131 : std::max(c, vocabMax131 + vocabCare131); // (everyday words are read like it)
        if (same < kInf) c = std::max(c, same + (more && e.rid == 1 ? std::max(vocabKeep, vocabCare131) : vocabKeep));
        if (pred < kInf && pred <= split + vocabPredSlack) c = std::max(c, pred + vocabPredKeep);
        return sameWord <= c ? kInf : c;
    }

    // The cheapest path of two or more model words over exactly reading [s, t) (word costs + the connections between
    // them), kInf when there is none. *pred: the same for the paths that cross a word boundary of an ordinary
    // phrase: the first word is a particle / auxiliary (赤|や黄色 for 焼き色), or the last word is a predicate or a
    // function word (verb other than a 連用形 - but the する of 放送|し is one -, adjective, auxiliary, particle,
    // conjunction: 合わせ|ず for 合わせ酢).
    int SpanSplitCost(size_t s, size_t t, int* pred = nullptr, bool wide = false, int* tail = nullptr) const {
        if (pred) *pred = kInf;
        if (tail) *tail = kInf;
        if (t <= s + 1) return kInf;
        struct End { uint16_t rid; bool fn; int32_t cost; };
        std::vector<std::vector<End>> ends(t - s + 1); // ends[p - s]: model paths from s that end at p, per rid / fn
        int result = kInf;
        auto func = [&](uint16_t lid) {
            const uint8_t g = _d->GroupOf(lid);
            return g == MappedStatDict::G_PARTICLE || g == MappedStatDict::G_AUX;
        };
        auto predicate = [&](uint16_t lid) {
            const uint8_t g = _d->GroupOf(lid);
            return (g == MappedStatDict::G_VERB && (!IsRenyouVerb(lid) || lid == 638)) || g == MappedStatDict::G_VERB_DEP ||
                   g == MappedStatDict::G_VERB_SUFFIX || g == MappedStatDict::G_AUX || g == MappedStatDict::G_PARTICLE ||
                   g == MappedStatDict::G_ADJ || g == MappedStatDict::G_ADJ_DEP || g == MappedStatDict::G_ADJ_SUFFIX ||
                   g == MappedStatDict::G_CONJ;
        };
        for (size_t p = s; p < t; ++p) {
            if (p > s && ends[p - s].empty()) continue;
            for (int k : _beginAt[p]) {
                const Node& nd = _nodes[(size_t)k];
                if (nd.end > t || nd.source != SRC_DICT || (p == s && nd.end == t)) continue;
                int c[2] = { kInf, kInf }; // by fn
                if (p == s) c[func(nd.lid) || (wide && _d->GroupOf(nd.lid) == MappedStatDict::G_VERB_DEP) ? 1 : 0] = nd.wcost;
                else for (const End& x : ends[p - s]) c[x.fn] = std::min(c[x.fn], x.cost + _d->Conn(x.rid, nd.lid) + nd.wcost);
                for (int f = 0; f < 2; ++f) {
                    if (c[f] >= kInf) continue;
                    if (nd.end == t) {
                        result = std::min(result, c[f]);
                        const bool ends = predicate(nd.lid) || (wide && AuxStem(nd));
                        if (pred && (f || ends)) *pred = std::min(*pred, c[f]);
                        if (tail && !f && ends) *tail = std::min(*tail, c[f]);
                        continue;
                    }
                    auto& v = ends[nd.end - s];
                    bool merged = false;
                    for (auto& x : v) if (x.rid == nd.rid && x.fn == (f != 0)) { x.cost = std::min(x.cost, c[f]); merged = true; break; }
                    if (!merged) v.push_back({ nd.rid, f != 0, c[f] });
                }
            }
        }
        return result;
    }

    // よう, そう, みたい ... (名詞,非自立 / 接尾,助動詞語幹): the end of a predicate, not of a compound
    static bool AuxStem(const Node& nd) {
        const std::wstring_view s(nd.surf, nd.surfLen);
        return s == L"よう" || s == L"そう" || s == L"みたい" || s == L"だけ" || s == L"なり";
    }

    // 動詞,自立 ... 連用形 (id.def)
    static bool IsRenyouVerb(uint16_t lid) {
        static constexpr uint16_t kIds[] = {596, 597, 615, 616, 626, 638, 644, 701, 702, 703, 704, 705, 706, 707, 717, 727,
                                            735, 742, 783, 784, 785, 786, 796, 803, 829, 830, 831, 832, 842, 847, 856};
        for (uint16_t x : kIds) if (x == lid) return true;
        return false;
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

    void Forward(size_t from = 0) {
        const size_t n = _reading.size();
        struct End { uint16_t rid; int32_t cost; int32_t node; uint16_t fl = 0; };
        struct LidBest { uint16_t lid; bool sh; int32_t cost; int32_t node; uint16_t fl = 0; };
        std::vector<End> ends;
        std::vector<LidBest> lidCache;
        auto collectEnds = [&](size_t pos) {
            ends.clear();
            if (pos == 0) { ends.push_back({ leftRid, 0, -1 }); return; }
            for (int k : _endAt[pos]) {
                const Node& nd = _nodes[(size_t)k];
                if (nd.fwd >= kInf) continue;
                bool merged = false;
                for (auto& e : ends) {
                    if (e.rid == nd.rid && e.fl == nd.fl) { if (nd.fwd < e.cost) { e.cost = nd.fwd; e.node = k; } merged = true; break; }
                }
                if (!merged) ends.push_back({ nd.rid, nd.fwd, k, nd.fl });
            }
        };
        for (size_t pos = from; pos < n; ++pos) {
            if (_beginAt[pos].empty()) continue;
            collectEnds(pos);
            if (ends.empty()) continue;
            lidCache.clear();
            for (int k : _beginAt[pos]) {
                Node& nd = _nodes[(size_t)k];
                const LidBest* hit = nullptr;
                const bool sh = nd.end - nd.start < 2;
                for (const auto& lc : lidCache) if (lc.lid == nd.lid && lc.sh == sh && lc.fl == nd.fl) { hit = &lc; break; }
                if (!hit) {
                    int bc = kInf, bn = -1;
                    for (const auto& e : ends) {
                        int c = e.cost + ConnAt(e.rid, nd.lid, pos, sh, e.fl, nd.fl);
                        if (c < bc) { bc = c; bn = e.node; }
                    }
                    lidCache.push_back({ nd.lid, sh, bc, bn, nd.fl });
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
        struct Beg { uint16_t lid; bool sh; int32_t cost; uint16_t fl = 0; }; // cost = wcost + bwd of the cheapest node with this lid
        struct RidBest { uint16_t rid; int32_t cost; uint16_t fl = 0; };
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
                    for (auto& b : begs) if (b.lid == nd.lid && b.sh == sh && b.fl == nd.fl) { if (c < b.cost) b.cost = c; merged = true; break; }
                    if (!merged) begs.push_back({ nd.lid, sh, c, nd.fl });
                }
            }
            ridCache.clear();
            for (int k : _endAt[pos]) {
                Node& nd = _nodes[(size_t)k];
                const RidBest* hit = nullptr;
                for (const auto& rc : ridCache) if (rc.rid == nd.rid && rc.fl == nd.fl) { hit = &rc; break; }
                if (!hit) {
                    int bc = kInf;
                    if (pos == n) bc = _d->Conn(nd.rid, 0);
                    else for (const auto& b : begs) { int c = ConnAt(nd.rid, b.lid, pos, b.sh, nd.fl, b.fl) + b.cost; if (c < bc) bc = c; }
                    ridCache.push_back({ nd.rid, bc, nd.fl });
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
            int c = ConnAt(nd.rid, x.lid, nd.end, x.end - x.start < 2, nd.fl, x.fl) + x.wcost + x.bwd;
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
            w.lid = nd.lid; w.rid = nd.rid; w.wcost = nd.wcost; w.source = nd.source; w.fl = nd.fl;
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
    std::vector<int> _listed; // v1.3.1: the nodes that are words of Vocab131.inc, by their beginning, the longest first
    std::vector<Node> _nodes;
    std::vector<std::vector<int>> _beginAt, _endAt;
    std::deque<std::wstring> _owned; // surfaces of nodes that do not point into the mapped model
    std::vector<char> _absorbAt;     // v1.2.8: a particle can be read at this position (absorbPen)
    std::vector<char> _numStart;     // v1.2.9: a numeral can start at this position (numPrefixPen)
    int _best = kInf;
    int _bestLast = -1;
};

#include "Seg1210.h" // v1.2.10: StatLattice::ApplySeg1210 / FlagPen
