// v1.3.2 (ADDY_TUNE keepKanji132, 0 = off): the notation rules of v1.2.4 - v1.2.10 write words outside the jouyou table in Kana (ぬれる, うそ, けんか).
// For the words of Keep132.inc that is not how people write: 300 writers of 182,000 new sentences, the web statistics of the model and MS-IME
// decided together. When the ranker has chosen the Kanji, they stay; the Kana spelling is the second candidate.
#pragma once
#include <string>
#include <string_view>
namespace AddyKeep {
struct Pair { std::wstring_view kanji, kana; };
inline constexpr Pair kPairs[] = {
#include "Keep132.inc"
};
// `a` = a text before the rules, `b` = after them: the words of the table get their Kanji back in `out`, every other change of `b` stays.
// false = there is nothing to give back
inline bool Undo(std::wstring_view a, std::wstring_view b, std::wstring& out) {
    out.clear();
    bool any = false;
    size_t i = 0, j = 0;
    while (i < a.size() || j < b.size()) {
        if (i < a.size() && j < b.size() && a[i] == b[j]) { out += a[i]; ++i; ++j; continue; }
        const Pair* best = nullptr;
        bool bestFits = false;
        if (i < a.size() && a[i] >= 0x4E00)
            for (const Pair& p : kPairs) {
                if (a[i] != p.kanji[0] || a.compare(i, p.kanji.size(), p.kanji) != 0 || b.compare(j, p.kana.size(), p.kana) != 0) continue;
                // both texts should go on alike after the word (錆び / さび: 錆 = さ, not さび)
                const std::wstring_view ra = a.substr(i + p.kanji.size(), 1), rb = b.substr(j + p.kana.size(), 1);
                const bool fits = ra == rb;
                if (!best || (fits && !bestFits) || (fits == bestFits && p.kana.size() > best->kana.size())) { best = &p; bestFits = fits; }
            }
        if (best && best->kanji == L"匙" && i > 0 && (a[i - 1] == L'大' || a[i - 1] == L'小')) best = nullptr; // 大さじ, 小さじ
        if (best) { out += best->kanji; i += best->kanji.size(); j += best->kana.size(); any = true; continue; }
        // another change: up to the next place where both texts go on alike
        size_t x = 0, y = 0;
        bool found = false;
        for (size_t s = 1; s <= 24 && !found; ++s)
            for (size_t q = 0; q <= s && !found; ++q) {
                if (i + q > a.size() || j + (s - q) > b.size()) continue;
                const std::wstring_view ra = a.substr(i + q), rb = b.substr(j + (s - q));
                if (ra.substr(0, 2) == rb.substr(0, 2)) { x = q; y = s - q; found = true; }
            }
        if (!found) { out += b.substr(j); break; }
        out += b.substr(j, y);
        i += x;
        j += y;
    }
    return any;
}
}