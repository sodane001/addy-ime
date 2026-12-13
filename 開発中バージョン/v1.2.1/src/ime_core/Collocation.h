#pragma once
// Addy IME v1.2.1 - collocation table.
//
// A word-frequency model (and MS-IME's whole-sentence conversion) picks the more frequent homophone whatever
// stands next to it: 経費を生産, 口座を開く -> 講座を開く, 雪が振って, 歯を -> 葉を磨いた. This table lists word pairs
// that belong together ("経費 + 精算", "歯 + 磨") so the neighbouring word decides.
//
// Data: dict/src/colloc_v121_*.tsv, compiled into CollocationData.inc by dict/src/build_v121_colloc.py.
//   { reading A, spelling A, reading prefix B, spelling prefix B, particles, dir }
// Two uses while converting clause by clause (see DictionaryEngine::PolishTopCandidate, rule G41):
//   first word  : the clause reads A + particle and the NEXT clause starts with B         -> spelling A + particle
//   second word : the converted text so far ends with spelling A + particle (+ a short gap)
//                 and the clause starts with B                                             -> spelling B + the rest

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

struct AddyCollocation {
    const wchar_t* ar;        // reading of the first word (Hiragana)
    const wchar_t* as;        // its spelling
    const wchar_t* br;        // reading prefix of the second word (Hiragana, 2+ characters)
    const wchar_t* bs;        // the spelling that replaces that prefix
    const wchar_t* particles; // "/"-separated particles allowed in between ("-" = none); "" = the default set
    uint8_t dir;              // 1 = decides the first word, 2 = the second, 3 = both
};

inline const AddyCollocation kAddyCollocations[] = {
    { L"", L"", L"", L"", L"", 0 }, // sentinel: the table is never empty
#include "CollocationData.inc"
};

class CollocationTable {
public:
    static const CollocationTable& Get() {
        static const CollocationTable table;
        return table;
    }

    size_t Size() const { return _count; }

    // The clause `reading` is "A + particle" and the next clause starts with B: returns spelling A + particle.
    // `lightPartner` (optional) = the deciding word is ある / ない / なる / する / いる / できる: these go with any
    // noun (自信がある / 地震がある), so the caller lets them fill in an unconverted word but not replace one Kanji
    // word by another. (火を|つける, 機嫌が|いい are specific enough and do replace.)
    bool DecideFirst(const std::wstring& reading, const std::wstring& nextClause, std::wstring& out,
                     bool* lightPartner = nullptr) const {
        if (lightPartner) *lightPartner = false;
        if (_count == 0 || reading.empty() || nextClause.size() < 2) return false;
        const size_t maxLen = reading.size() < _maxAr ? reading.size() : _maxAr;
        for (size_t len = maxLen; len >= 1; --len) {
            std::wstring_view rest = std::wstring_view(reading).substr(len);
            std::wstring_view base;
            if (!SplitParticle(rest, base)) continue;
            auto it = _byAr.find(std::wstring_view(reading).substr(0, len));
            if (it == _byAr.end()) continue;
            for (uint32_t idx : it->second) {
                const AddyCollocation& e = kAddyCollocations[idx];
                if (!(e.dir & 1) || !ParticleAllowed(e, base)) continue;
                std::wstring_view br(e.br);
                if (nextClause.size() >= br.size() && std::wstring_view(nextClause).substr(0, br.size()) == br) {
                    out.assign(e.as);
                    out.append(rest);
                    if (lightPartner) *lightPartner = IsUniversalPredicate(e.bs);
                    return true;
                }
            }
        }
        return false;
    }

    // The converted text so far ends with spelling A + particle (+ at most `kMaxGap` more characters) and the clause
    // `reading` starts with B: returns spelling B + the rest of the reading.
    bool DecideSecond(const std::wstring& prevContext, const std::wstring& reading, std::wstring& out) const {
        if (_count == 0 || prevContext.empty() || reading.size() < 2) return false;
        const size_t maxLen = reading.size() < _maxBr ? reading.size() : _maxBr;
        for (size_t len = maxLen; len >= 2; --len) {
            auto it = _byBr.find(std::wstring_view(reading).substr(0, len));
            if (it == _byBr.end()) continue;
            for (uint32_t idx : it->second) {
                const AddyCollocation& e = kAddyCollocations[idx];
                if (!(e.dir & 2)) continue;
                if (!FollowsFirstWord(e, prevContext)) continue;
                out.assign(e.bs);
                out.append(reading, len, std::wstring::npos);
                return true;
            }
        }
        return false;
    }

    // Topic forms: the partner word is not next to this clause but somewhere else in the same sentence
    // (サッカーの代表戦を友達の家で|かんせんした -> 観戦した, 図書館は改修工事のため来月まで|きゅうかんします -> 休館します).
    // Only a specific partner counts (two or more Kanji / Katakana, no Hiragana), and only when every matching
    // entry agrees on the spelling.

    // `sentenceSoFar` = the text of the clauses before this one. Returns spelling B + the rest of the reading.
    bool DecideSecondTopic(const std::wstring& sentenceSoFar, const std::wstring& reading, std::wstring& out) const {
        if (_count == 0 || sentenceSoFar.size() < 2 || reading.size() < 2) return false;
        const size_t maxLen = reading.size() < _maxBr ? reading.size() : _maxBr;
        for (size_t len = maxLen; len >= 2; --len) {
            auto it = _byBr.find(std::wstring_view(reading).substr(0, len));
            if (it == _byBr.end()) continue;
            const wchar_t* found = nullptr;
            bool conflict = false;
            for (uint32_t idx : it->second) {
                const AddyCollocation& e = kAddyCollocations[idx];
                if (!(e.dir & 2) || !IsSpecific(e.as) || !IsSpecific(e.bs)) continue;
                if (sentenceSoFar.find(e.as) == std::wstring::npos) continue;
                if (found && std::wstring_view(found) != std::wstring_view(e.bs)) { conflict = true; break; }
                found = e.bs;
            }
            if (conflict) return false;
            if (found) {
                out.assign(found);
                out.append(reading, len, std::wstring::npos);
                return true;
            }
        }
        return false;
    }

    // The clause `reading` is "A + particle" and one of the later clauses starts with B: returns spelling A + particle.
    bool DecideFirstTopic(const std::wstring& reading, const std::vector<std::wstring>& clauses, size_t firstLater,
                          std::wstring& out) const {
        if (_count == 0 || reading.empty() || firstLater >= clauses.size()) return false;
        const size_t maxLen = reading.size() < _maxAr ? reading.size() : _maxAr;
        for (size_t len = maxLen; len >= 2; --len) {
            std::wstring_view rest = std::wstring_view(reading).substr(len);
            std::wstring_view base;
            if (!SplitParticle(rest, base)) continue;
            auto it = _byAr.find(std::wstring_view(reading).substr(0, len));
            if (it == _byAr.end()) continue;
            const wchar_t* found = nullptr;
            bool conflict = false;
            for (uint32_t idx : it->second) {
                const AddyCollocation& e = kAddyCollocations[idx];
                if (!(e.dir & 1) || !IsSpecific(e.as) || !IsSpecific(e.bs)) continue;
                std::wstring_view br(e.br);
                if (br.size() < 3) continue;
                bool hit = false;
                for (size_t k = firstLater; k < clauses.size() && !hit; ++k) {
                    hit = clauses[k].size() >= br.size() && std::wstring_view(clauses[k]).substr(0, br.size()) == br;
                }
                if (!hit) continue;
                if (found && std::wstring_view(found) != std::wstring_view(e.as)) { conflict = true; break; }
                found = e.as;
            }
            if (conflict) return false;
            if (found) {
                out.assign(found);
                out.append(rest);
                return true;
            }
        }
        return false;
    }

private:
    static constexpr size_t kMaxGap = 4; // たくさん / いっぱい / すこし between the particle and the second word

    static bool IsUniversalPredicate(const wchar_t* bs) {
        static constexpr std::wstring_view kStems[] = {
            L"ある", L"あり", L"あっ", L"あれ", L"あろ", L"ない", L"なか", L"なく", L"なけ", L"なる", L"なり", L"なっ",
            L"なら", L"なれ", L"なろ", L"する", L"して", L"した", L"しま", L"しな", L"いる", L"いて", L"いた", L"いま",
            L"いな", L"でき"};
        std::wstring_view s(bs);
        for (auto st : kStems) if (s.size() >= st.size() && s.substr(0, st.size()) == st) return true;
        return false;
    }

    // Two or more characters, all Kanji / Katakana: 図書館, サッカー, 試合 (not 人, not 行く, not もら).
    static bool IsSpecific(const wchar_t* w) {
        size_t n = 0;
        for (; w[n]; ++n) {
            wchar_t c = w[n];
            if (!(IsKanji(c) || (c >= 0x30A1 && c <= 0x30FC))) return false;
        }
        return n >= 2;
    }

    CollocationTable() {
        const size_t n = sizeof(kAddyCollocations) / sizeof(kAddyCollocations[0]);
        for (size_t i = 1; i < n; ++i) {
            const AddyCollocation& e = kAddyCollocations[i];
            std::wstring_view ar(e.ar), br(e.br);
            if (ar.empty() || br.size() < 2 || !e.as[0] || !e.bs[0]) continue;
            _byAr[ar].push_back((uint32_t)i);
            _byBr[br].push_back((uint32_t)i);
            if (ar.size() > _maxAr) _maxAr = ar.size();
            if (br.size() > _maxBr) _maxBr = br.size();
            ++_count;
        }
    }

    static bool IsKanji(wchar_t c) { return (c >= 0x4E00 && c <= 0x9FFF) || c == 0x3005; }

    // rest = "" | particle | particle + は/も (には, でも, からは ...). `base` = the particle without は/も.
    static bool SplitParticle(std::wstring_view rest, std::wstring_view& base) {
        static constexpr std::wstring_view kParticles[] = {
            L"を", L"が", L"に", L"で", L"は", L"も", L"の", L"と", L"へ", L"から", L"まで", L"より", L"や"};
        base = rest;
        if (rest.empty()) return true;
        for (auto p : kParticles) if (rest == p) return true;
        if (rest.size() >= 2 && (rest.back() == L'は' || rest.back() == L'も')) {
            std::wstring_view head = rest.substr(0, rest.size() - 1);
            static constexpr std::wstring_view kCompound[] = {L"に", L"で", L"と", L"へ", L"から", L"まで", L"より"};
            for (auto p : kCompound) if (head == p) { base = head; return true; }
        }
        return false;
    }

    static bool ParticleAllowed(const AddyCollocation& e, std::wstring_view base) {
        std::wstring_view spec(e.particles);
        if (spec.empty()) return true; // default set (already validated by SplitParticle), or no particle
        size_t pos = 0;
        while (pos <= spec.size()) {
            size_t slash = spec.find(L'/', pos);
            if (slash == std::wstring_view::npos) slash = spec.size();
            std::wstring_view p = spec.substr(pos, slash - pos);
            if (p == L"-" ? base.empty() : p == base) return true;
            pos = slash + 1;
        }
        return false;
    }

    // Does `prev` end with e.as + particle + (short gap)?
    static bool FollowsFirstWord(const AddyCollocation& e, const std::wstring& prev) {
        std::wstring_view as(e.as);
        size_t pos = prev.rfind(as);
        if (pos == std::wstring::npos) return false;
        // 日 inside 毎日, 火 inside 花火: a one-kanji word glued to a kanji before it is part of another word.
        if (as.size() == 1 && IsKanji(as[0]) && pos > 0 && IsKanji(prev[pos - 1])) return false;
        std::wstring_view after = std::wstring_view(prev).substr(pos + as.size());
        if (after.size() > 3 + kMaxGap) return false;
        // longest particle first
        for (size_t plen = after.size() < 3 ? after.size() : 3;; --plen) {
            std::wstring_view part = after.substr(0, plen), base;
            std::wstring_view gap = after.substr(plen);
            if (SplitParticle(part, base) && ParticleAllowed(e, base) && gap.size() <= kMaxGap &&
                (plen > 0 || gap.empty()) && GapOk(gap) && !AuxAfterTe(gap, e.br)) return true;
            if (plen == 0) break;
        }
        return false;
    }

    // The gap is a verb in its て form and the second word starts like an auxiliary (写真を|やって|みたい,
    // 荷物を|持って|いく, 資料を|作って|おく): that verb, not the second word, belongs to the first word.
    static bool AuxAfterTe(std::wstring_view gap, std::wstring_view br) {
        if (gap.empty() || br.empty() || (gap.back() != L'て' && gap.back() != L'で')) return false;
        static constexpr std::wstring_view kAux = L"みいくおあしもほ";
        return kAux.find(br[0]) != std::wstring_view::npos;
    }

    // The gap may hold an adverb (たくさん, 少し, よく) but no punctuation and no second particle-marked phrase.
    static bool GapOk(std::wstring_view gap) {
        for (wchar_t c : gap) {
            if (c == L'、' || c == L'。' || c == L'を' || c == L'が' || c == L'？' || c == L'！' || c == L' ') return false;
        }
        return true;
    }

    std::unordered_map<std::wstring_view, std::vector<uint32_t>> _byAr, _byBr;
    size_t _maxAr = 0, _maxBr = 0, _count = 0;
};
