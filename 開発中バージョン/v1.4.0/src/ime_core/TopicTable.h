#pragma once
// Addy IME v1.2.8 (ADDY_TUNE topic128) - homophones told apart by the topic of the sentence.
//
// The collocation table (Collocation.h) decides a homophone by the word right next to it. Many choices are made by a
// word further away instead: 歯が痛くて…|きゅうかん|対応 is 急患 (歯, 痛), 図書館は|月曜|きゅうかん is 休館; 保険の…|ほしょう
// is 保障, 製品の…|ほしょう is 保証. This table lists, for each spelling of such a reading, words that are commonly used
// together with it (its topic). A clause whose current spelling has no topic word in the sentence while another
// spelling of the same reading has one is switched to that spelling.
//
// Data: topic_v128.tsv (reading, spelling, topic words, flags), compiled by build_topic.py into TopicData.inc:
//   { reading, spelling, "word|word|~weak|...", need, flags }
//   need  : how many different topic words must stand in the sentence for this spelling to be chosen (default 1)
//   flags : 1 = the word must be followed by a particle or a Kanji / Katakana word (いっかい|の, not いっかい|行った),
//           2 = by a particle (one-Kanji words: せき|が, not 席|替え); either may also end the phrase (初夏の|こう|、),
//           4 = a verb / adjective stem (送, 冷め): only at the start of the clause, followed by its Hiragana ending
//   The current spelling is kept when the dictionary knows the compound it forms with the rest of the clause and not
//   the compound the new spelling would form (先行|研究, 国民健康|保険, 新|幹線 stay).
//   A word marked '~' only keeps this spelling (it never makes the engine switch to it): 月 for 期間, 部 for 佐藤.
//   A word marked '^' counts half (two of them make one): common words that point to a spelling only together
//   (お店 + 予約 -> 幹事).
//   A one-Kanji topic word counts only as a word of its own (本 in この本を, not in 日本 / 本当).

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

struct AddyTopicEntry {
    const wchar_t* reading;  // Hiragana
    const wchar_t* spelling; // the spelling of that reading (a verb / adjective: its stem, 送 / 贈)
    const wchar_t* topics;   // '|'-separated topic words; '~' = weak (keeps, never switches), '^' = counts half
    uint8_t need;            // topic words needed to switch to this spelling
    uint8_t flags;           // 1 = a particle or a word must follow, 2 = a particle must follow, 4 = verb / adjective stem
};

inline std::wstring* gTopicTrace = nullptr; // (the simulator's trace: the engine appends each decision here)

inline const AddyTopicEntry kAddyTopics[] = {
    { L"", L"", L"", 0, 0 }, // sentinel: the table is never empty
#include "TopicData.inc"
};

// v1.2.9 (ADDY_TUNE nctx129 bit 1): the same table with scenes (topic_v128.tsv + topic_v129.tsv, build_topic129.py).
// A scene is a bag of words used in one kind of situation (office, school, hospital, disaster); a spelling that
// belongs to a scene takes every word of it as a half topic word, so two words of the scene switch to it and one
// keeps it. A word '-X' is a suffix: it counts at the end of a compound (総務課 for -課, 保育園 for -園).
inline const AddyTopicEntry kAddyTopics129[] = {
    { L"", L"", L"", 0, 0 },
#include "TopicData129.inc"
};

class TopicTable {
public:
    // known(reading, surface): the dictionary has `surface` for `reading` (a compound such as 安全保障, 先行研究).
    using KnownFn = std::function<bool(const std::wstring&, const std::wstring&)>;

    static const TopicTable& Get() {
        static const TopicTable t;
        return t;
    }
    static const TopicTable& Get129() {
        static const TopicTable t(kAddyTopics129, sizeof(kAddyTopics129) / sizeof(kAddyTopics129[0]));
        return t;
    }

    // The clause reads `reading` and is rendered `eff`; `context` is the rest of the sentence as rendered ('|' between
    // clauses). The word may stand at the start of the clause (こうざで -> 口座で) or, with `suffixToo`, at its end before
    // a Hiragana tail (ぼきさんきゅうは -> 簿記三級は). `phraseEnd`: the clause ends the phrase (punctuation or the end of
    // the sentence follows), so a word without a particle is still a noun there (初夏の|こう). `known` (may be null) says
    // whether the dictionary has a compound. `out` receives the rendering with the spelling the topic asks for.
    bool Decide(const std::wstring& reading, const std::wstring& eff, const std::wstring& context, std::wstring& out,
                bool suffixToo, bool phraseEnd, const KnownFn* known, std::wstring* why = nullptr,
                bool suruOk = false, const std::wstring* nearCtx = nullptr) const {
        if (reading.size() < 2 || eff.empty() || _byReading.empty()) return false;
        // At the start of the clause.
        for (size_t len = (reading.size() < _maxLen ? reading.size() : _maxLen); len >= 2; --len) {
            auto it = _byReading.find(std::wstring_view(reading).substr(0, len));
            if (it == _byReading.end()) continue;
            for (const Spelling& x : it->second) {
                if (eff.size() < x.text.size() || eff.compare(0, x.text.size(), x.text) != 0) continue;
                const std::wstring rest = eff.substr(x.text.size());
                const std::wstring_view restR = std::wstring_view(reading).substr(len);
                // a Hiragana rest is the reading's rest (送|ったら = おく|ったら), else a word follows (口座|番号)
                if (IsHira(rest) && rest != restR) continue;
                if ((x.flags & 4) && !IsHira(rest)) continue; // (a stem is followed by its ending: 熱|燗 is no 熱い)
                // The word begins a compound (口座|番号の, 先行|研究): the compound's own reading and spelling.
                std::wstring compR, compE;
                size_t w = 0;
                while (w < rest.size() && !IsHiraChar(rest[w])) ++w;
                if (w > 0) {
                    const std::wstring tailE = rest.substr(w);
                    if (reading.size() > tailE.size() && reading.compare(reading.size() - tailE.size(), tailE.size(), tailE) == 0) {
                        compR = reading.substr(0, reading.size() - tailE.size());
                        compE = rest.substr(0, w);
                    }
                }
                if (Try(it->second, x, L"", rest, context, phraseEnd, compR, compE, false, known, out, why, suruOk, nearCtx)) return true;
            }
        }
        if (!suffixToo) return false;
        // At the end of the clause, before its Hiragana tail (particles): 簿記|さんきゅう|は, 二|がっき|の, ご|とうち.
        size_t tail = 0;
        while (tail < eff.size() && IsHiraChar(eff[eff.size() - 1 - tail])) ++tail;
        if (tail >= reading.size() || tail >= eff.size()) return false;
        if (reading.compare(reading.size() - tail, tail, eff, eff.size() - tail, tail) != 0) return false;
        const std::wstring coreR = reading.substr(0, reading.size() - tail);
        const std::wstring coreE = eff.substr(0, eff.size() - tail);
        const std::wstring t = eff.substr(eff.size() - tail);
        if (coreR.size() < 3) return false;
        for (size_t len = (coreR.size() - 1 < _maxLen ? coreR.size() - 1 : _maxLen); len >= 2; --len) {
            auto it = _byReading.find(std::wstring_view(coreR).substr(coreR.size() - len));
            if (it == _byReading.end()) continue;
            for (const Spelling& x : it->second) {
                if ((x.flags & 4) || x.text.size() < 2) continue; // (見|直す, 入|学: a one-Kanji word or a stem ends a compound)
                if (coreE.size() <= x.text.size() || coreE.compare(coreE.size() - x.text.size(), x.text.size(), x.text) != 0) continue;
                const std::wstring head = coreE.substr(0, coreE.size() - x.text.size());
                if (IsHiraChar(head.back()) && head.size() > 1) continue; // (only a prefix such as ご / お may be Hiragana)
                if (Try(it->second, x, head, t, context, phraseEnd, coreR, head, true, known, out, why, suruOk, nearCtx)) return true;
            }
        }
        return false;
    }

private:
    struct Spelling {
        std::wstring text;
        std::vector<std::wstring> strong, weak, half;
        int need = 1;
        int flags = 0;
    };
    std::unordered_map<std::wstring_view, std::vector<Spelling>> _byReading;
    size_t _maxLen = 0;

    static bool IsHiraChar(wchar_t c) { return (c >= 0x3041 && c <= 0x3096) || c == L'ー'; }
    static bool IsHira(std::wstring_view s) {
        for (wchar_t c : s) if (!IsHiraChar(c)) return false;
        return true;
    }
    static bool IsKanji(wchar_t c) { return (c >= 0x4E00 && c <= 0x9FFF) || c == L'々'; }

    TopicTable(const AddyTopicEntry* table = kAddyTopics, size_t n = sizeof(kAddyTopics) / sizeof(kAddyTopics[0])) {
        for (size_t i = 1; i < n; ++i) {
            const AddyTopicEntry& e = table[i];
            Spelling s;
            s.text = e.spelling;
            s.need = e.need ? e.need : 1;
            s.flags = e.flags;
            std::wstring_view t(e.topics);
            size_t p = 0;
            while (p <= t.size()) {
                size_t q = t.find(L'|', p);
                if (q == std::wstring_view::npos) q = t.size();
                std::wstring_view w = t.substr(p, q - p);
                if (!w.empty() && w[0] == L'~') {
                    if (w.size() > 1) s.weak.emplace_back(w.substr(1));
                } else if (!w.empty() && w[0] == L'^') {
                    if (w.size() > 1) s.half.emplace_back(w.substr(1));
                } else if (!w.empty()) {
                    s.strong.emplace_back(w);
                }
                p = q + 1;
            }
            const std::wstring_view r(e.reading);
            _byReading[r].push_back(std::move(s));
            if (r.size() > _maxLen) _maxLen = r.size();
        }
    }

    // Does `w` stand in `text`? A one-Kanji word only as a word of its own (歯 in 歯が, not in 歯車; 本 not in 日本).
    static bool Has(const std::wstring& text, const std::wstring& w) {
        // v1.2.9 (topic_v129.tsv only): '-X' = X at the end of a compound (総務課, 保育園), not before more Kanji (課長)
        if (w.size() >= 2 && w[0] == L'-') {
            const std::wstring x = w.substr(1);
            for (size_t p = text.find(x); p != std::wstring::npos; p = text.find(x, p + 1)) {
                const size_t e = p + x.size();
                if (p > 0 && IsKanji(text[p - 1]) && !(e < text.size() && IsKanji(text[e]))) return true;
            }
            return false;
        }
        if (w.size() != 1 || !IsKanji(w[0])) return text.find(w) != std::wstring::npos;
        for (size_t p = text.find(w); p != std::wstring::npos; p = text.find(w, p + 1)) {
            const bool before = p > 0 && IsKanji(text[p - 1]);
            const bool after = p + 1 < text.size() && IsKanji(text[p + 1]);
            if (!before && !after) return true;
        }
        return false;
    }
    static int Count(const std::vector<std::wstring>& words, const std::wstring& text) {
        int n = 0;
        for (const auto& w : words) if (Has(text, w)) ++n;
        return n;
    }

    static bool SuruForm(const std::wstring& rest) {
        for (std::wstring_view p : {L"する", L"すれ", L"した", L"して", L"しま", L"しな", L"しよう", L"しそう", L"しつつ", L"しており",
                                    L"される", L"され", L"させ", L"せず", L"せよ", L"できる", L"できな", L"でき"})
            if (rest.size() >= p.size() && std::wstring_view(rest).substr(0, p.size()) == p) return true;
        return rest == L"し";
    }
    static bool FollowOk(const std::wstring& rest, bool particleOnly, bool phraseEnd) {
        if (rest.empty()) return phraseEnd;
        const wchar_t c = rest[0];
        if (std::wstring_view(L"のがにをでとはもへやだまよか").find(c) != std::wstring_view::npos) return true;
        return !particleOnly && !IsHiraChar(c); // a word written in Kanji / Katakana follows (一階|フロア, 口座|番号)
    }

    // `x` is the current spelling, `head` + x + `rest` the current rendering of the clause. When the word is part of a
    // compound (`compR` = its reading, `compE` = the other part, before x when `compBefore`), a compound the dictionary
    // knows is kept unless the new one is known too (安全保障, 国民健康保険, 先行研究, 延長保育 stay).
    static bool Try(const std::vector<Spelling>& group, const Spelling& x, const std::wstring& head, const std::wstring& rest,
                    const std::wstring& context, bool phraseEnd, const std::wstring& compR, const std::wstring& compE,
                    bool compBefore, const KnownFn* known, std::wstring& out, std::wstring* why,
                    bool suruOk = false, const std::wstring* nearCtx = nullptr) {
        // (the clause's own rest is no evidence: 公開|してしまった must not count しまった for 後悔)
        const std::wstring text = context + L"|" + head;
        // v1.2.9 (nctx129 bit 16): a weak word (~) keeps the current spelling only next to it (いい|感じ, not
        // 幹事に…|いい|お店): `nearCtx` = the clauses right before and after this one.
        const std::wstring nearText = nearCtx ? *nearCtx + L"|" + head : text;
        if (Count(x.strong, text) + Count(x.weak, nearText) + Count(x.half, text) > 0) return false; // it has its own topic
        const Spelling* best = nullptr;
        int bestN = 0; // (in half words: a word counts 2)
        bool tie = false;
        for (const Spelling& y : group) {
            if (&y == &x || y.text == x.text) continue;
            const int ny = 2 * Count(y.strong, text) + Count(y.half, text);
            if (ny < 2 * y.need) continue;
            if (ny > bestN) { best = &y; bestN = ny; tie = false; }
            else if (ny == bestN) tie = true;
        }
        if (!best || tie) return false;
        const int fl = x.flags | best->flags;
        // v1.2.9 (nctx129 bit 8): a noun of する (flag 8 = 'v' in the table: 協議|する, 冠水|した, 仮装|して) is still that noun
        if ((fl & 3) && !FollowOk(rest, (fl & 2) != 0, phraseEnd) && !(suruOk && (best->flags & 8) && !(fl & 2) && SuruForm(rest))) return false;
        if (known && *known && !compR.empty() && !compE.empty()) {
            const std::wstring cur = compBefore ? compE + x.text : x.text + compE;
            const std::wstring neu = compBefore ? compE + best->text : best->text + compE;
            if ((*known)(compR, cur) && !(*known)(compR, neu)) return false;
        }
        out = head + best->text + rest;
        if (why) {
            *why = x.text + L">" + best->text + L":";
            for (const auto& w : best->strong) if (Has(text, w)) *why += L" " + w;
            for (const auto& w : best->half) if (Has(text, w)) *why += L" ^" + w;
        }
        return true;
    }
};
