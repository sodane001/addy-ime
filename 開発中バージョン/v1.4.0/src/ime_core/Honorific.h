#pragma once
#include <algorithm>
#include <iterator>
#include <string>
#include <string_view>
#include "StatEngine.h"

// v1.3.4. An inflected verb and a first name can share the same reading
// (進む / 進). Treat an explicit honorific as evidence, never a bare name.
namespace AddyHonorific {
    struct Given { std::wstring_view kana, first, second; };
    inline constexpr Given names[] = {
#include "GivenNames134.inc"
    };

    struct Match {
        std::wstring_view head, suffix, preferred, other;
        bool word = false;   // けいさん = 計算, ふじさん = 富士山, etc.
        bool listed = false;
        std::wstring Tail() const {
            if (suffix.substr(0, 2) == L"さま") return L"様" + std::wstring(suffix.substr(2));
            return std::wstring(suffix);
        }
    };

    inline bool Find(const MappedStatDict& dict, std::wstring_view r, Match& m, bool afterFamily = false,
                     bool explicitChoice = false) {
        if (!dict.IsOpen() || r.size() < 4 || r.size() > 13) return false;
        // The suffix must end at a clause boundary, with at most a particle.
        size_t at = std::wstring_view::npos, len = 0;
        for (auto s : {std::wstring_view(L"さん"), std::wstring_view(L"ちゃん"), std::wstring_view(L"くん"), std::wstring_view(L"さま")}) {
            const size_t pos = r.rfind(s);
            if (pos == std::wstring_view::npos || pos < 2 || pos > 7) continue;
            const auto tail = r.substr(pos + s.size());
            if (!tail.empty() && tail != L"は" && tail != L"に" && tail != L"が" && tail != L"の" && tail != L"へ" &&
                tail != L"を" && tail != L"と" && tail != L"も" && tail != L"から" && tail != L"には" &&
                tail != L"にも" && tail != L"です" && tail != L"、") continue;
            at = pos;
            len = s.size();
            break;
        }
        if (!len) return false;
        const auto head = r.substr(0, at);
        // Kinship, job titles, forms of address and common expressions.
        for (auto s : {L"おにい", L"おねえ", L"おじ", L"おば", L"にい", L"ねえ", L"あか", L"かあ", L"とう",
                       L"おとう", L"おかあ", L"おじい", L"おばあ", L"かみ", L"みな", L"たく", L"だんな",
                       L"おく", L"おきゃく", L"おこ", L"おや", L"はなや", L"うさぎ", L"くま", L"ねこ", L"わん",
                       L"おかげ", L"どなた", L"おひ", L"おつかれ", L"ごくろう", L"ごちそう", L"ほとけ", L"おう", L"あり",
                       L"ひめ", L"おひめ", L"その", L"この", L"きゃく", L"おおや", L"おかみ", L"おいしゃ", L"おまえ", L"きみ"})
            if (head == s) return false;
        const auto* it = std::lower_bound(std::begin(names), std::end(names), head,
            [](const Given& x, std::wstring_view y){ return x.kana < y; });
        const Given* g = it != std::end(names) && it->kana == head ? it : nullptr;
        uint32_t n = 0;
        const auto* tokens = dict.Lookup(head, n);
        const AddyStatToken* family = nullptr;
        const AddyStatToken* given = nullptr;
        for (uint32_t k = 0; k < n; ++k) {
            const auto& t = tokens[k];
            if ((t.lid != 1923 && t.lid != 1922) || dict.Surface(t).empty()) continue;
            auto& best = t.lid == 1923 ? family : given;
            if (!best || t.cost < best->cost) best = &t;
        }
        // ちゃん alone is a weak clue for a surname. A saved preference on
        // the combined reading is stronger evidence for that clause boundary.
        const bool familyFirst = !afterFamily && family && family->cost <= 4450 &&
                                 (explicitChoice || (r.substr(at, len) != L"ちゃん" &&
                                                     (!given || family->cost + 420 < given->cost)));
        if (!g && (head.size() < 3 || !(familyFirst || (given && given->cost <= 3850)))) return false;
        m.head = head;
        m.suffix = r.substr(at);
        m.listed = g != nullptr;
        m.preferred = familyFirst ? dict.Surface(*family) : g ? g->first : dict.Surface(*given);
        m.other = !g ? std::wstring_view() : familyFirst ? g->first : g->second;
        // Do not force a different reading of an established word even when a
        // name exists. It can still be reached in the list without retyping.
        m.word = false;
        tokens = dict.Lookup(r.substr(0, at + len), n);
        for (uint32_t k = 0; k < n; ++k) {
            if (tokens[k].cost <= 7500) {
                m.word = true;
                break;
            }
        }
        return !m.preferred.empty();
    }

    // A full name needs both a likely family name and an attested given
    // name with an honorific. A standalone "さとう" can just as well be 砂糖.
    inline std::wstring_view Family(const MappedStatDict& dict, std::wstring_view kana) {
        if (kana.size() < 2 || kana.size() > 6 || !dict.IsOpen()) return {};
        uint32_t n = 0;
        const auto* tokens = dict.Lookup(kana, n);
        std::wstring_view best;
        int cost = 4250;
        for (uint32_t i = 0; i < n; ++i) {
            if (tokens[i].lid != 1923 || tokens[i].cost >= cost) continue;
            const auto text = dict.Surface(tokens[i]);
            if (text.size() < 2 || !std::all_of(text.begin(), text.end(), [](wchar_t c) {
                return (c >= 0x4e00 && c <= 0x9fff) || c == L'々';
            })) continue;
            best = text;
            cost = tokens[i].cost;
        }
        return best;
    }

    // Already a single dictionary entry, e.g. a person's complete name,
    // or a regional product (石川県産). Don't reinterpret it as two names.
    inline bool Established(const MappedStatDict& dict, std::wstring_view full, std::wstring_view tail) {
        if (!dict.IsOpen()) return false;
        uint32_t n = 0;
        const auto* tokens = dict.Lookup(full, n);
        for (uint32_t i = 0; i < n; ++i) if (tokens[i].lid == 1921) return true;
        const size_t length = tail.substr(0, 3) == L"ちゃん" ? 3 : 2;
        const auto word = std::wstring(full) + std::wstring(tail.substr(0, length));
        tokens = dict.Lookup(word, n);
        for (uint32_t i = 0; i < n; ++i) if (tokens[i].cost <= 8000) return true;
        return false;
    }

    inline bool IsName(const MappedStatDict& dict, const Match& m, std::wstring_view text) {
        size_t len = m.suffix.size();
        if (text.size() <= len || text.substr(text.size() - len) != m.suffix) {
            if ((m.suffix.substr(0, 2) != L"くん" && m.suffix.substr(0, 2) != L"さま") || text.size() < len) return false;
            --len;
            const auto tail = text.substr(text.size() - len);
            if (tail[0] != (m.suffix[0] == L'く' ? L'君' : L'様') || tail.substr(1) != m.suffix.substr(2)) return false;
        }
        const auto root = text.substr(0, text.size() - len);
        if (root == m.preferred || root == m.other) return true;
        if (m.listed && (root == m.head || (m.suffix[0] == L'く' && len != m.suffix.size()))) return false;
        uint32_t n = 0;
        const auto* t = dict.Lookup(m.head, n);
        for (uint32_t k = 0; k < n; ++k)
            if (t[k].lid >= 1921 && t[k].lid <= 1923 && t[k].cost <= 5000 && dict.Surface(t[k]) == root) return true;
        return false;
    }
}
