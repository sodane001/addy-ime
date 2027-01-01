#pragma once
#include <cstdint>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

// v1.2.11 (ADDY_TUNE rank1211): what the ranking of a sentence's renderings looks at besides their costs.
//
// Units: the content words of a sentence, each as one key whatever its ending: n会議, v取 (取る, 取った), v集ま, j高, Kvかけ一 (かける, かけた),
//   Kうどん, C〇階 (a counter after any number). Which words stand in one sentence more often than by chance is learned for these keys
//   (v1.2.10 took pairs of Kanji out of the text instead: 飲み|会 / 会|員, and nothing for words in Kana).
// Features: single facts about a rendering - a word with its part of speech, a word with its reading, two neighbours, two content
//   words with the particles between them ... Each has a weight that was fitted on sentences written for this project so that the
//   right rendering comes out before the model's other ones (a log-linear model; tools in dict\src\usage_v1211).
// Classes: what a content word is about (01-85: weather, cooking, trains, tax ...) and what it is (101-180: a person, a tool, a price; for
//   verbs the kind of movement), written down by hand for some 32,000 words. 掃除 and ほうき were never seen in one sentence with this
//   word, but other words about cleaning were.
// Both are computed here, for the conversion and for the tools that make the table, so that the two cannot differ.
namespace AddyRank {
    // per part of speech: bits 0-4 its kind, bits 5-6 the letters its ending has (3 = 来), bits 7-11 the class of a verb
    static constexpr uint16_t kLid[] = {
#include "RankLids.inc"
    };
    // u unknown, n noun, v verb, j adjective, s する, P name, T time noun, R pronoun, C counter, S suffix, N number, A adverb, X prefix, p particle,
    // x auxiliary, y dependent verb, z dependent adjective, m mark, o other noun, c conjunction, d adnominal, i interjection
    static constexpr wchar_t kKinds[] = L"unvjsPTRCSNAXpxyzmocdi", kClasses[] = L"?一来文形五カガサタナバマラワハア";
    enum Kind { U, Noun, Verb, Adj, Suru, Name, Time, Pronoun, Counter, Suffix, Number, Adverb, Prefix, Particle, Aux, DepVerb, DepAdj, Mark, Other, Conj, Adnominal, Interj };
    inline uint16_t Info(uint16_t lid) { return lid < std::size(kLid) ? kLid[lid] : 0; }
    inline int KindOf(uint16_t lid) { return Info(lid) & 31; }
    inline bool Function(int kind) { return kind == Particle || kind == Aux || kind == DepVerb || kind == DepAdj || kind == Mark || kind == Conj; }

    inline uint64_t Mix(uint64_t h) {
        h ^= h >> 33; h *= 0xff51afd7ed558ccdull; h ^= h >> 33; h *= 0xc4ceb9fe1a85ec53ull; h ^= h >> 33;
        return h;
    }
    inline uint64_t Hash(std::wstring_view s) {
        uint64_t h = 0xcbf29ce484222325ull;
        for (const wchar_t c : s) { h ^= (uint16_t)c; h *= 0x100000001b3ull; }
        return Mix(h);
    }

    inline bool IsKanji(wchar_t c) { return (c >= 0x4E00 && c <= 0x9FFF) || c == 0x3005; }
    inline bool HasKanji(std::wstring_view s) { for (const wchar_t c : s) if (IsKanji(c)) return true; return false; }
    inline bool IsHira(std::wstring_view s) { for (const wchar_t c : s) if (!((c >= 0x3041 && c <= 0x3096) || c == 0x30FC)) return false; return !s.empty(); }
    inline bool IsKata(std::wstring_view s) { for (const wchar_t c : s) if (!((c >= 0x30A1 && c <= 0x30F4) || c == 0x30FC)) return false; return s.size() >= 2; }
    inline size_t LeadingNumber(std::wstring_view s) {
        size_t n = 0;
        while (n < s.size() && std::wstring_view(L"〇一二三四五六七八九十百千万億兆何数0123456789０１２３４５６７８９").find(s[n]) != std::wstring_view::npos) ++n;
        return n;
    }
    inline bool IsNumber(std::wstring_view s, uint16_t lid) { return KindOf(lid) == Number || (!s.empty() && LeadingNumber(s) == s.size()); }

    // Verbs in Kana that stand in every other sentence and say nothing about the words around them.
    inline bool Common(std::wstring_view stem) {
        for (const std::wstring_view w : {L"す", L"あ", L"い", L"な", L"でき", L"くる", L"や", L"み", L"もら", L"くれ", L"しま", L"お", L"おも", L"くださ", L"いただ", L"ござ", L"おっしゃ", L"いらっしゃ", L"ゆ", L"ござい", L"なさ", L"いた"}) if (stem == w) return true;
        return false;
    }

    // The key of the word `s` in `out`; empty = the word is no unit. afterNumber: a number stands before it.
    inline void UnitKey(std::wstring_view s, uint16_t lid, bool afterNumber, std::wstring& out) {
        out.clear();
        const uint16_t f = Info(lid);
        const int k = f & 31;
        if (s.empty()) return;
        if (k == Counter && afterNumber) { out = L"C〇"; out += s; return; }
        const size_t digits = LeadingNumber(s);
        if (digits && digits < s.size() && (k == Noun || k == Time || k == Counter)) { out = L"C〇"; out += s.substr(digits); return; }
        if (k == Verb || k == Adj) {
            const size_t cut = f >> 5 & 3;
            std::wstring_view stem = s;
            if (cut == 3) { if (s[0] != L'来') return; stem = s.substr(0, 1); }
            else if (cut && s.size() > cut) stem = s.substr(0, s.size() - cut);
            const wchar_t type = k == Verb ? L'v' : L'j';
            if (IsHira(s)) {
                if (Common(stem) || (k == Adj && stem.size() < 2)) return;
                out = L'K'; out += type; out += stem; out += kClasses[f >> 7 & 31];
            } else { out = type; out += stem; }
        } else if (k == Counter) {
            if (HasKanji(s) || IsKata(s)) { out = L'C'; out += s; }
        } else if (k == Noun) {
            if (IsHira(s)) { if (s.size() >= 2) { out = L'K'; out += s; } }
            else if (HasKanji(s) || IsKata(s)) { out = L'n'; out += s; }
        }
    }

    struct Word { std::wstring_view reading, surface; uint16_t lid; uint8_t term = 0, whole = 0; }; // term (v1.3.1): 1 = a word of the lists in Vocab131.inc, 2 = one of the dictionary words in it; whole: Kana of the whole word, where this is its first part
    static constexpr size_t kMostClasses = 6;
    struct Unit { uint64_t key; int word; uint8_t classes = 0, cls[kMostClasses] = {}; }; // each key once, in the order of the text; its classes: AddyUsageTable::Classes
    inline bool Topic(uint8_t c) { return c < 100; }

    inline void Units(const std::vector<Word>& w, std::vector<Unit>& out, std::vector<std::wstring>* names = nullptr) {
        out.clear();
        std::wstring k;
        bool number = false;
        for (size_t i = 0; i < w.size(); ++i) {
            UnitKey(w[i].surface, w[i].lid, number, k);
            number = IsNumber(w[i].surface, w[i].lid);
            if (k.empty()) continue;
            const uint64_t h = Hash(k);
            bool have = false;
            for (const Unit& u : out) have |= u.key == h;
            if (have) continue;
            out.push_back({ h, (int)i });
            if (names) names->push_back(k);
        }
    }

    // One clause typed on its own has weights of its own: what is usual there (うちの, 帰る, 地震で) is another matter than what fits a sentence.
    inline uint64_t Solo(uint64_t feature) { return Mix(feature ^ 0x736F6C6F736F6C6Full); }

    // Every feature of a rendering: add(hash). begins / ends = the rendering is the beginning / the end of its sentence.
    // classBits (from the table): 1 = a content word and what another one is about, 2 = what two content words are about, 4 = a content word, the
    // particles after it and the class of the next one (and the other way round), 8 = two classes with the particles between them,
    // 16 = a content word and what kind of thing another one is, 32 = a class and the particle after it.
    template <class F> void Features(const std::vector<Word>& w, const std::vector<Unit>& u, bool begins, bool ends, uint32_t classBits, F&& add) {
        static const uint64_t kBegin = Hash(L"^"), kEnd = Hash(L"$");
        uint64_t before = kBegin;
        int kindBefore = 31;
        std::vector<uint64_t> spelled(w.size());
        for (size_t i = 0; i < w.size(); ++i) {
            const uint64_t s = spelled[i] = Hash(w[i].surface);
            const int k = KindOf(w[i].lid);
            add(Mix(s * 3 + (uint64_t)k * 0x9E3779B97F4A7C15ull + 1));                                      // the word as this part of speech
            add(Mix(s * 5 + Hash(w[i].reading) + 6));                                                       // ... read like this
            add(Mix(7ull << 56 | w[i].lid));                                                                // the exact part of speech
            add(Mix(11ull << 56 | (uint64_t)k << 32 | (w[i].reading.size() & 255) << 8 | (w[i].surface.size() & 255))); // how long, how short in writing
            for (const wchar_t c : w[i].surface) if (IsKanji(c)) add(Mix(12ull << 56 | (uint16_t)c));       // its Kanji
            if (w[i].term) add(Mix((20ull + w[i].term) << 56 | (uint64_t)k << 8 | ((w[i].whole ? w[i].whole : w[i].reading.size()) < 12 ? (w[i].whole ? w[i].whole : w[i].reading.size()) : 12))); // v1.3.1: a term of the word lists, by its length
        }
        for (size_t i = 0; i <= w.size(); ++i) {
            const uint64_t s = i < w.size() ? spelled[i] : kEnd;
            const int k = i < w.size() ? KindOf(w[i].lid) : 30;
            if ((i || begins) && (i < w.size() || ends)) {
                add(Mix(before * 7 + s * 11 + 2));                                                          // two neighbours
                add(Mix(8ull << 56 | (uint64_t)kindBefore << 8 | (uint64_t)k));                             // their parts of speech
                const bool fa = i && Function(kindBefore), fb = i < w.size() && Function(k);
                if (fa != fb) add(Mix((fa ? before : (uint64_t)(kindBefore + 1) << 40) * 13 + (fb ? s : (uint64_t)(k + 1) << 40) * 17 + 9)); // を before a verb, まで after a time ...
            }
            before = s;
            kindBefore = k;
        }
        std::wstring between;
        for (size_t i = 0; i < u.size(); ++i) {
            if (i + 1 < u.size()) {
                between.clear();
                for (int q = u[i].word + 1; q < u[i + 1].word; ++q) between += w[(size_t)q].surface;
                if (between.size() <= 6) add(Mix(u[i].key * 19 + u[i + 1].key * 23 + Hash(between) * 29 + 3)); // 席|を|取
            }
            for (size_t j = i + 1; j < u.size(); ++j) add(Mix((u[i].key + u[j].key) * 31 + 4));              // two content words anywhere
        }
        if (!classBits) return;
        for (size_t i = 0; i < u.size(); ++i) for (size_t j = i + 1; j < u.size(); ++j) {
            const Unit &a = u[i], &b = u[j];
            for (int q = 0; q < b.classes; ++q) if (classBits & (Topic(b.cls[q]) ? 1 : 16)) add(Mix(a.key * 103 + b.cls[q] * 0x9E3779B97F4A7C15ull + 14)); // 洗剤 ... something about cleaning
            for (int q = 0; q < a.classes; ++q) if (classBits & (Topic(a.cls[q]) ? 1 : 16)) add(Mix(b.key * 103 + a.cls[q] * 0x9E3779B97F4A7C15ull + 14));
            if ((classBits & 2) && a.classes && b.classes) {
                uint64_t same = 0;
                for (int q = 0; q < a.classes; ++q) if (Topic(a.cls[q])) for (int r = 0; r < b.classes; ++r) if (a.cls[q] == b.cls[r]) { ++same; add(Mix(16ull << 56 | a.cls[q])); }
                if (same) add(Mix(17ull << 56 | same));                                                     // both about the same thing
                else if (Topic(a.cls[0]) && Topic(b.cls[0])) {
                    const uint64_t x = a.cls[0] < b.cls[0] ? a.cls[0] : b.cls[0], y = a.cls[0] < b.cls[0] ? b.cls[0] : a.cls[0];
                    add(Mix(18ull << 56 | x << 8 | y));
                    add(Mix(19ull << 56));
                }
            }
        }
        if (classBits & 12) for (size_t i = 0; i + 1 < u.size(); ++i) {
            const Unit &a = u[i], &b = u[i + 1];
            between.clear();
            for (int q = a.word + 1; q < b.word; ++q) between += w[(size_t)q].surface;
            if (between.size() > 6) continue;
            const uint64_t m = Hash(between) * 29;
            if (classBits & 4) {
                for (int q = 0; q < b.classes; ++q) if (!Topic(b.cls[q])) add(Mix(a.key * 109 + (uint64_t)b.cls[q] * 113 + m + 15));
                for (int q = 0; q < a.classes; ++q) if (!Topic(a.cls[q])) add(Mix((uint64_t)a.cls[q] * 127 + b.key * 131 + m + 16));
            }
            if (classBits & 8) for (int q = 0; q < a.classes; ++q) if (!Topic(a.cls[q])) for (int r = 0; r < b.classes; ++r) if (!Topic(b.cls[r])) add(Mix((uint64_t)a.cls[q] * 137 + b.cls[r] * 0x9E3779B97F4A7C15ull + m + 17));
        }
        if (classBits & 32) for (const Unit& a : u) {
            const size_t q = (size_t)a.word + 1;
            const uint64_t next = q < w.size() ? (Function(KindOf(w[q].lid)) ? spelled[q] : (uint64_t)(KindOf(w[q].lid) + 1) << 40) : kEnd;
            for (int r = 0; r < a.classes; ++r) if (!Topic(a.cls[r])) add(Mix((uint64_t)a.cls[r] * 139 + next * 149 + 18));
        }
    }
}
