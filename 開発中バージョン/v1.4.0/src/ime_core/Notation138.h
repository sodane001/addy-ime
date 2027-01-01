#pragma once

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <string_view>

// v1.3.8. Noun spellings attested by the training texts. Each pair
// keeps one reading. The lexical list contains no complete sentence.
namespace AddyNotation138 {
using View = std::wstring_view;
struct Entry {
    View reading, before, after;
    bool prefer;
};
inline constexpr Entry kPairs[] = {
#include "Notation138Data.inc"
};

struct Choice {
    const Entry* entry = nullptr;
    View ending{};
};

inline const Entry* Find(View reading, View before) {
    const auto start = std::lower_bound(std::begin(kPairs), std::end(kPairs), reading,
        [](const Entry& p, View r) { return p.reading < r; });
    for (auto p=start; p!=std::end(kPairs) && p->reading==reading; ++p)
        if (p->before==before) return p;
    return nullptr;
}

// An unconverted kana noun must be the entire input. A written noun
// missing okurigana can also be followed by a particle or a copula.
// Do not extend this to arbitrary suffixes or to compounds.
template<size_t N>
inline Choice Choose(View reading, View current, bool alone, int mode,
                     const wchar_t* const (&endings)[N]) {
    if (current==reading) {
        if (!alone || !(mode&8)) return {};
        return {Find(reading,current),{}};
    }
    // A single word can look like a noun with a particle. Use the
    // learned prior only when the incumbent actually ends that way.
    if ((mode&8) && alone && current.size()>=2 && !reading.empty() &&
        current.back()==reading.back() && current[current.size()-2]>=L'一') {
        if (const auto* p=Find(reading,{})) return {p,{}};
    }
    if (!(mode&4) || current.empty() || current.front()<L'一') return {};
    for (const wchar_t* s:endings) {
        const View tail=s;
        if (reading.size()<=tail.size() || current.size()<=tail.size()) continue;
        const auto n=reading.size()-tail.size(), m=current.size()-tail.size();
        if (reading.substr(n)!=tail || current.substr(m)!=tail) continue;
        const auto* pair=Find(reading.substr(0,n),current.substr(0,m));
        if (pair && pair->reading!=pair->before && (pair->prefer || alone)) return {pair,tail};
    }
    return {};
}
// A pinned or demoted spelling that was not originally in the list must
// still exist on the next conversion. Match only forms we can generate.
template<size_t N>
inline bool CanGenerate(View reading, View candidate, const wchar_t* const (&endings)[N]) {
    for (const wchar_t* s:endings) {
        const View tail=s;
        if (reading.size()<=tail.size() || candidate.size()<=tail.size()) continue;
        const auto n=reading.size()-tail.size(), m=candidate.size()-tail.size();
        if (reading.substr(n)!=tail || candidate.substr(m)!=tail) continue;
        const auto stem=reading.substr(0,n);
        const auto it=std::lower_bound(std::begin(kPairs),std::end(kPairs),stem,
            [](const Entry& p, View r) { return p.reading < r; });
        for (auto p=it; p!=std::end(kPairs) && p->reading==stem; ++p)
            if (p->prefer && !p->before.empty() && p->reading!=p->before &&
                p->after==candidate.substr(0,m)) return true;
    }
    return false;
}
} // namespace AddyNotation138
