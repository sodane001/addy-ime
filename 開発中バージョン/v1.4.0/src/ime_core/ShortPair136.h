#pragma once
#include "ShortPhrase.h"
#include "StatEngine.h"
#include <initializer_list>

// A short, fully inflected verb can immediately follow its object or
// subject in speech. Existing word-pair rules normally need a clause
// boundary at that point. If it is absent, try the *whole* reading.
class AddyShortPair136 {
    using View = std::wstring_view;
    static bool CanOmit(View particles) {
        while (!particles.empty()) {
            auto sep = particles.find(L'/');
            auto p = particles.substr(0, sep);
            if (p == L"を" || p == L"が" || p == L"-") return true;
            if (sep == View::npos) break;
            particles.remove_prefix(sep+1);
        }
        return false;
    }
    static bool Ending(wchar_t klass, View rest) {
        if (rest.empty()) return false;
        const bool one = klass == L'1';
        const auto* row = CollocationTable::GodanRow(klass);
        if (!one && !row) return false;
        const auto c = rest.front();
        const auto tail = rest.substr(one ? 0 : 1);
        auto among = [](View x, std::initializer_list<View> choices) {
            return std::find(choices.begin(), choices.end(), x) != choices.end();
        };
        if ((one ? c == L'る' : c == row[2]) &&
            among(rest.substr(1), {L"", L"よ", L"ね", L"の", L"かな", L"のか"})) return true;
        if ((one || c == row[0]) &&
            among(tail, {L"ない", L"ないよ", L"ないの", L"なくて", L"なかった", L"なきゃ"})) return true;
        if ((one || c == row[1]) &&
            among(tail, {L"たい", L"ます", L"ますか", L"ました", L"ましたか", L"ません", L"ましょう"})) return true;
        if (!one && c != row[5]) return false;
        if (tail.empty()) return false;
        const bool voiced = View(L"gnbm").find(klass) != View::npos;
        if (tail.front() == (voiced ? L'だ' : L'た'))
            return among(tail.substr(1), {L"", L"よ", L"ね", L"の", L"かな", L"ら", L"んだ", L"のか"});
        if (tail.front() == (voiced ? L'で' : L'て'))
            return among(tail.substr(1), {L"", L"ね", L"よ", L"る", L"るの", L"た", L"いた", L"いる", L"ます",
                                         L"ない", L"ほしい", L"くれる", L"ください", L"きた", L"たよ", L"るよ"});
        if (tail.front() == (voiced ? L'ど' : L'と'))
            return among(tail.substr(1), {L"く", L"いて", L"いた"});
        if (tail.front() == (voiced ? L'じ' : L'ち'))
            return among(tail.substr(1), {L"ゃう", L"ゃった"});
        return false;
    }

    // A single inflected predicate or a compound verb wins over a possible
    // particle omission: 書き上げた, 話し始めた, 咲かなかった.
    static bool Predicate(View s, size_t boundary) {
        static const auto verbs = [] {
            std::unordered_map<View, std::wstring> index;
            for (const auto& e : kAddyCollocLemmas) {
                if (!*e.sr) continue;
                auto& classes = index[e.sr];
                if (classes.find(e.klass) == View::npos) classes.push_back(e.klass);
            }
            return index;
        }();
        // The past negative spans the nominal boundary in e.g. 咲かなかった.
        if (s.substr(boundary-1, 4) == L"なかった") return true;
        for (size_t n = 1; n < s.size(); ++n) {
            auto it = verbs.find(s.substr(0, n));
            if (it == verbs.end()) continue;
            for (auto k : it->second) {
                if (CollocationTable::ConjOk(k, s.substr(n), n)) return true;
                // The first word could itself be a verb's continuative form.
                auto row = CollocationTable::GodanRow(k);
                if ((k == L'1' && n == boundary) ||
                    (row && n+1 == boundary && row[1] == s[n])) return true;
            }
        }
        return false;
    }

#include "Short138.inc"
public:
    static AddyShortPhrase::Match Find(View whole, const MappedStatDict& dict, int minimum=6) {
        if (!dict.IsOpen() || whole.size() < 4 || whole.size() > 20) return {};
        auto s = whole;
        while (!s.empty() && View(L"。！？、!?…").find(s.back()) != View::npos) s.remove_suffix(1);
        if (s.size() < 4 || s.size() > 16) return {};
        static const auto pairs = [] {
            std::unordered_map<View, std::vector<const AddyCollocLemma*>> byNoun;
            for (const auto& e : kAddyCollocLemmas) {
                if (!*e.ar || !*e.sr || e.klass == L'i' || !CanOmit(e.particles)) continue;
                byNoun[e.ar].push_back(&e);
            }
            return byNoun;
        }();
        std::wstring best;
        bool strong = false;
        size_t boundary = 0, stemEnd = 0;
        for (size_t n = 1; n <= 8 && n+2 <= s.size(); ++n) {
            auto it = pairs.find(s.substr(0, n));
            if (it == pairs.end()) continue;
            for (const auto* e : it->second) {
                const View stem(e->sr);
                if (n + stem.size() < 3 || s.substr(n, stem.size()) != stem) continue;
                const auto at = n + stem.size();
                if (!Ending(e->klass, s.substr(at))) continue;
                std::wstring spelling(e->as);
                spelling += e->ss;
                spelling += whole.substr(at);
                if (best.empty()) {
                    best = std::move(spelling);
                    boundary = n;
                    stemEnd = at;
                } else if (best != spelling || boundary != n || stemEnd != at) {
                    return {}; // another plausible reading or boundary
                }
                strong |= e->dir == 3 && !CollocationTable::KanaStem(*e) && View(e->as) != e->ar;
            }
        }
        int freq=0;
        if (!strong && (!best.empty() || !minimum || !Learned138(whole,s,best,boundary,stemEnd,freq,minimum))) return {};
        if (Predicate(s,boundary)) return {};
        // A token spanning both components can be a single verb or an
        // adjective that the narrower collocation vocabulary does not know.
        // Look it up only after finding an otherwise valid omitted pair.
        auto cursor = dict.Root();
        for (size_t j = 0; j < s.size() && dict.Advance(cursor, s[j]); ++j) {
            if (j + 1 < stemEnd && j + 1 != boundary) continue;
            uint32_t count = 0;
            const auto* tokens = dict.Exact(cursor, count);
            for (uint32_t k = 0; k < count; ++k) {
                const auto g = dict.GroupOf(tokens[k].lid);
                if (j + 1 == boundary) {
                    // Also protect compound verbs with a rarer first verb.
                    if (g == MappedStatDict::G_VERB && StatLattice::RenyouVerb(tokens[k].lid)) return {};
                } else if (g == MappedStatDict::G_VERB || g == MappedStatDict::G_ADJ) return {};
            }
        }
        return {std::move(best), s.size(), 3, freq};
    }
};
