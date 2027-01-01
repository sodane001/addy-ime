#pragma once
// Addy IME v1.2.10 (ADDY_TUNE topic1210, a sum of bits, default all; 0 = v1.2.9): nouns of one reading told apart by
// weighing the whole sentence.
//
// The topic table of v1.2.8 / v1.2.9 (TopicTable.h) switches a clause only when the current spelling has no word of its
// own in the sentence and another spelling has one. This table adds what a reader also uses:
//   - how common each spelling is in everyday sentences (`base`): 早退 against 相対, 消火器 against 消化器. A spelling
//     without any evidence gives way to a much more common one; the common one gives way only to evidence;
//   - what stands right before / after the word: 幹事|を引き受ける, 感じ|がする, 史上|最多, 完走|できた, 市内|で at the
//     start of a sentence;
//   - what the grammar allows: 深刻 / 快調 (na-adjectives) never take が / を (申告が必要), 快晴 no する (改正する);
//   - words anywhere in the sentence, and scenes (bags of words of one situation), as in TopicTable.h.
// Each piece of evidence is worth points (in steps of a likelihood ratio: a word of its own 4, half a word or a scene word
// 2, a particle and a word right after it 6, the base 0-5); the clause is switched when another spelling scores at least `margin` (2) more than the current one.
//
// Data: noun_v1210 (n1.txt - n5.txt, scenes.txt), compiled by build_noun1210.py into HomoNounData.inc / HomoNounScene.inc.
//   { reading, spelling, base, flags, cost, "clue|clue|..." }
//   flags : 1 = する can follow, 2 = a na-adjective (な / に), 4 = only a na-adjective (never が / を / は / も),
//           8 = no noun (a verb form or Kana): listed only so that it can give way, 16 = never part of a compound (昨日),
//           32 = no word at all (夜な気): the base alone may replace it
//   cost  : the word cost of the statistical model / 10 (999 = not in it)
//   clue  : [!][^ or .]kind + text; '!' = against this spelling, '^' = half weight, '.' = a quarter (a bare particle)
//           (none) a word anywhere in the sentence; '=' the text right after the word (the rest of the clause and the
//           clauses after it); '>' the start of the next clause; '<' the text right before the word; '@n' = scene n
//           '=$' / '<$' = the end / the start of a phrase; '=する' = any form of する; '=だ' = です / だ / なので ...
//           '<#' = a Kanji or Katakana word right before it, without a particle (価格|以上, 事故|防止)
//           '~' = a word in the clause right before or after
//           Of the '=' clues only the best one counts, and so of '<' and '>'.

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace homonoun {

struct Row {
    const wchar_t* reading;
    const wchar_t* spelling;
    int8_t base;
    uint8_t flags;
    int16_t cost;
    const wchar_t* clues;
};

inline const wchar_t* const kScenes[] = {
    L"",
#include "HomoNounScene.inc"
};
inline const Row kRows[] = {
    { L"", L"", 0, 0, 999, L"" }, // sentinel
#include "HomoNounData.inc"
};

struct Options {
    int bits = 0;
    int margin = 2;       // points another spelling must score above the current one
    int strong = 4;       // a word of its own
    int half = 2;         // half a word, a scene word
    int adjacent = 6;     // the words right after it: a particle and a verb or noun (を設立, が出る)
    int capStrong = 8;    // most points from words anywhere
    int capHalf = 6;      // most points from half words and scenes
};

// The clause and the sentence around it, as rendered and as typed.
struct Input {
    const std::wstring& reading;   // the clause's reading
    const std::wstring& eff;       // its current rendering
    const std::wstring& prev;      // everything before it, rendered
    const std::wstring& prevR;     // ... as typed
    const std::wstring& next;      // everything after it, rendered
    const std::wstring& nextR;     // ... as typed
    const std::wstring& near1;     // the clauses right before and after, rendered ('|' between)
    const std::wstring& nextClause;  // the next clause, rendered
    const std::wstring& nextClauseR; // ... as typed
    bool alone;                    // the only clause of the input: only its own rest is evidence
    int keep;                      // extra points for the current spelling (an earlier pass or a table row chose it)
    const std::wstring& want;      // the rendering a collocation row asks for ("" = none)
};

// Is the spelling a dictionary word of this reading? (main = of the main dictionary, not only of the net / extra ones)
using KnownFn = std::function<bool(const std::wstring& reading, const std::wstring& spelling, bool main)>;

class Table {
public:
    static const Table& Get() {
        static const Table t;
        return t;
    }

    bool Decide(const Input& in, const Options& opt, const KnownFn* known, std::wstring& out, std::wstring* why = nullptr) const {
        const std::wstring& reading = in.reading;
        const std::wstring& eff = in.eff;
        if (reading.size() < 2 || eff.empty() || _byReading.empty()) return false;
        // 1. At the start of the clause; also after one honorific ご / お (ご|講演の).
        for (size_t off = 0; off <= 1; ++off) {
            if (off == 1) {
                if (reading.size() < 4 || eff.size() < 3) break;
                if (reading[0] != L'ご' && reading[0] != L'お') break;
                if (eff[0] != reading[0] && eff[0] != L'御') break;
            }
            const std::wstring head = eff.substr(0, off);
            const std::wstring_view rr = std::wstring_view(reading).substr(off);
            for (size_t len = (rr.size() < _maxLen ? rr.size() : _maxLen); len >= 2; --len) {
                auto it = _byReading.find(rr.substr(0, len));
                if (it == _byReading.end()) continue;
                const Spelling* x = nullptr;
                for (const Spelling& s : it->second) {
                    if (eff.size() < off + s.text.size() || eff.compare(off, s.text.size(), s.text) != 0) continue;
                    if (!x || s.text.size() > x->text.size()) x = &s;
                }
                if (!x) continue;
                const std::wstring rest = eff.substr(off + x->text.size());
                const std::wstring restR(rr.substr(len));
                if (IsHira(rest) && rest != restR) continue; // (another word: its okurigana is part of the reading)
                std::wstring compR, compE;
                size_t w = 0;
                while (w < rest.size() && !IsHiraChar(rest[w])) ++w;
                if (w > 0) {
                    const std::wstring tailE = rest.substr(w);
                    if (reading.size() > tailE.size() && reading.compare(reading.size() - tailE.size(), tailE.size(), tailE) == 0) {
                        compR = reading.substr(off, reading.size() - off - tailE.size());
                        compE = rest.substr(0, w);
                    }
                }
                if (Try(it->second, *x, in, opt, head, rest, restR, compR, compE, false, known, out, why)) return true;
                return false; // the longest reading of the table decides
            }
        }
        // 2. At the end of a compound, before the Kana tail of the clause (役員|選考|の).
        if (!(opt.bits & 4)) return false;
        size_t tail = 0;
        while (tail < eff.size() && IsHiraChar(eff[eff.size() - 1 - tail])) ++tail;
        if (tail >= reading.size() || tail >= eff.size()) return false;
        if (reading.compare(reading.size() - tail, tail, eff, eff.size() - tail, tail) != 0) return false;
        const std::wstring coreR = reading.substr(0, reading.size() - tail), coreE = eff.substr(0, eff.size() - tail);
        const std::wstring t = eff.substr(eff.size() - tail);
        if (coreR.size() < 4) return false;
        for (size_t len = (coreR.size() - 1 < _maxLen ? coreR.size() - 1 : _maxLen); len >= 3; --len) {
            auto it = _byReading.find(std::wstring_view(coreR).substr(coreR.size() - len));
            if (it == _byReading.end()) continue;
            const Spelling* x = nullptr;
            for (const Spelling& s : it->second) {
                if (s.text.size() < 2 || (s.flags & 8) || coreE.size() <= s.text.size() ||
                    coreE.compare(coreE.size() - s.text.size(), s.text.size(), s.text) != 0) continue;
                if (!x || s.text.size() > x->text.size()) x = &s;
            }
            if (!x) continue;
            const std::wstring head = coreE.substr(0, coreE.size() - x->text.size());
            if (IsHiraChar(head.back()) && head.size() > 1) continue;
            return Try(it->second, *x, in, opt, head, t, t, coreR, head, true, known, out, why);
        }
        return false;
    }

private:
    enum Kind : uint8_t { K_ANY, K_FOLLOW, K_NEXT, K_PREV, K_NEAR, K_SCENE };
    struct Clue { Kind kind; uint8_t weight; bool against; std::wstring text; int scene; }; // weight: 4 = whole, 2 = half, 1 = quarter
    struct Spelling {
        std::wstring text;
        int base = 0;
        int flags = 0;
        int cost = 999;
        std::vector<Clue> clues;
    };
    std::unordered_map<std::wstring_view, std::vector<Spelling>> _byReading;
    std::vector<std::vector<std::wstring>> _scenes;
    size_t _maxLen = 0;

    static bool IsHiraChar(wchar_t c) { return (c >= 0x3041 && c <= 0x3096) || c == L'ー'; }
    static bool IsHira(std::wstring_view s) {
        for (wchar_t c : s) if (!IsHiraChar(c)) return false;
        return true;
    }
    static bool IsKanji(wchar_t c) { return (c >= 0x4E00 && c <= 0x9FFF) || c == L'々'; }
    static bool IsKata(wchar_t c) { return (c >= 0x30A1 && c <= 0x30FA) || c == L'ー'; }
    static bool IsPunct(wchar_t c) { return std::wstring_view(L"、。，．,.！？!?…「」『』（）()　 ").find(c) != std::wstring_view::npos; }
    static bool Starts(std::wstring_view s, std::wstring_view p) { return s.size() >= p.size() && s.substr(0, p.size()) == p; }
    static bool Ends(std::wstring_view s, std::wstring_view p) { return s.size() >= p.size() && s.substr(s.size() - p.size()) == p; }

    static std::vector<std::wstring> Split(std::wstring_view t) {
        std::vector<std::wstring> v;
        size_t p = 0;
        while (p <= t.size()) {
            size_t q = t.find(L'|', p);
            if (q == std::wstring_view::npos) q = t.size();
            if (q > p) v.emplace_back(t.substr(p, q - p));
            p = q + 1;
        }
        return v;
    }

    Table() {
        const size_t ns = sizeof(kScenes) / sizeof(kScenes[0]);
        for (size_t i = 0; i < ns; ++i) _scenes.push_back(Split(kScenes[i]));
        const size_t n = sizeof(kRows) / sizeof(kRows[0]);
        for (size_t i = 1; i < n; ++i) {
            const Row& e = kRows[i];
            Spelling s;
            s.text = e.spelling;
            s.base = e.base;
            s.flags = e.flags;
            s.cost = e.cost;
            for (std::wstring& c : Split(e.clues)) {
                Clue k{ K_ANY, 4, false, L"", 0 };
                size_t p = 0;
                if (p < c.size() && c[p] == L'!') { k.against = true; ++p; }
                if (p < c.size() && c[p] == L'^') { k.weight = 2; ++p; }
                else if (p < c.size() && c[p] == L'.') { k.weight = 1; ++p; }
                if (p < c.size()) {
                    switch (c[p]) {
                        case L'=': k.kind = K_FOLLOW; ++p; break;
                        case L'>': k.kind = K_NEXT; ++p; break;
                        case L'<': k.kind = K_PREV; ++p; break;
                        case L'~': k.kind = K_NEAR; ++p; break;
                        case L'@': k.kind = K_SCENE; ++p; break;
                        default: break;
                    }
                }
                k.text = c.substr(p);
                if (k.text.empty()) continue;
                if (k.kind == K_SCENE) k.scene = std::stoi(k.text);
                s.clues.push_back(std::move(k));
            }
            const std::wstring_view r(e.reading);
            _byReading[r].push_back(std::move(s));
            if (r.size() > _maxLen) _maxLen = r.size();
        }
    }

    // The place of `w` in `text` from `from` on, as a word: a one-Kanji word only on its own (歯 in 歯が, not 歯車), a
    // short Katakana word not inside a longer one (パン, not パンツ), '-X' at the end of a compound (総務課).
    static size_t FindWord(const std::wstring& text, const std::wstring& w, size_t& len) {
        if (w.size() >= 2 && w[0] == L'-') {
            const std::wstring x = w.substr(1);
            len = x.size();
            for (size_t p = text.find(x); p != std::wstring::npos; p = text.find(x, p + 1)) {
                const size_t e = p + x.size();
                if (p > 0 && IsKanji(text[p - 1]) && !(e < text.size() && IsKanji(text[e]))) return p;
            }
            return std::wstring::npos;
        }
        len = w.size();
        const bool oneKanji = w.size() == 1 && IsKanji(w[0]);
        bool kata = w.size() <= 3;
        for (wchar_t c : w) kata = kata && IsKata(c);
        for (size_t p = text.find(w); p != std::wstring::npos; p = text.find(w, p + 1)) {
            const wchar_t b = p > 0 ? text[p - 1] : 0, a = p + w.size() < text.size() ? text[p + w.size()] : 0;
            if (oneKanji && (IsKanji(b) || IsKanji(a))) continue;
            if (kata && (IsKata(b) || IsKata(a))) continue;
            return p;
        }
        return std::wstring::npos;
    }

    static bool SuruForm(std::wstring_view rest) {
        for (std::wstring_view p : {L"する", L"すれ", L"した", L"して", L"しま", L"しな", L"しよう", L"しそう", L"しつつ", L"しており",
                                    L"され", L"させ", L"さぜ", L"せず", L"せよ", L"しろ", L"でき", L"しちゃ", L"しと", L"すん", L"しやす", L"しにく",
                                    L"いたし", L"いたす", L"いただ", L"くださ", L"なさ", L"しすぎ", L"しか", L"し、", L"し始", L"し終", L"し続", L"し直", L"しはじ", L"しおわ", L"しつづ", L"しなお"})
            if (Starts(rest, p)) return p == L"しか" ? Starts(rest, L"しかけ") || Starts(rest, L"しかた") : p != L"でき" || !Starts(rest, L"できれい");
        return rest == L"し";
    }
    static bool Copula(std::wstring_view rest) {
        for (std::wstring_view p : {L"です", L"でし", L"だ", L"なので", L"なのに", L"なのは", L"なのが", L"なのか", L"なん", L"じゃ", L"である", L"であり", L"であっ",
                                    L"でも", L"では", L"らし"})
            if (Starts(rest, p)) return !Starts(rest, L"だけ") && !Starts(rest, L"でも") && !Starts(rest, L"では") || Starts(rest, L"ではな");
        return false;
    }
    // May a noun be followed by this Kana rest of its clause? (a particle, the copula; する for a サ変 noun; な / さ for a
    // na-adjective)
    static bool FollowOk(int flags, std::wstring_view rest) {
        if (rest.empty() || !IsHiraChar(rest[0]) || IsPunct(rest[0])) return true;
        if (SuruForm(rest)) return (flags & 1) != 0;
        for (std::wstring_view p : {L"の", L"が", L"に", L"を", L"で", L"と", L"は", L"も", L"へ", L"や", L"か", L"だ", L"まで", L"より", L"なら", L"など",
                                    L"なの", L"なん", L"なし", L"さえ", L"しか", L"こそ", L"ばかり", L"ほど", L"くらい", L"ぐらい", L"ごと", L"じゃ",
                                    L"って", L"らし", L"みたい", L"ね", L"よ", L"さん", L"さま", L"くん", L"ちゃん", L"、"})
            if (Starts(rest, p)) return !(Starts(rest, L"より") && false);
        if (rest[0] == L'な' || rest[0] == L'さ' || rest[0] == L'そ') return (flags & 6) != 0;
        return false;
    }

    static bool FollowMatch(const std::wstring& tok, const std::wstring& f, const std::wstring& fr) {
        if (tok == L"$") return f.empty() || IsPunct(f[0]);
        if (tok == L"する") return SuruForm(f) || Starts(f, L"出来") || (SuruForm(fr) && !Starts(fr, L"でき")); // (公園で|昨日 is no できる)
        if (tok == L"だ") return Copula(f);
        if (tok == L"で") return Starts(f, L"で") && !Copula(f) && !Starts(f, L"でき");
        if (tok == L"さ") return Starts(f, L"さ") && !SuruForm(f) && !SuruForm(fr);
        if (tok == L"な") {
            if (!Starts(f, L"な")) return false;
            for (std::wstring_view p : {L"なの", L"なん", L"なら", L"など", L"なし", L"なく", L"なっ", L"なる", L"なり", L"ない"}) if (Starts(f, p)) return false;
            return true;
        }
        return Starts(f, tok) || (tok.size() >= 2 && Starts(fr, tok));
    }

    struct View {
        std::wstring text;            // the rest of the sentence and the other part of a compound ('|' between)
        std::wstring follow, followR; // what stands right after the word
        std::wstring before, beforeR; // what stands right before it
        const Input* in;
    };

    // Does the text right after the word match one of the spelling's own clues (兄弟|げんか)? Then it may follow it.
    static bool FollowClue(const Spelling& s, const View& v) {
        for (const Clue& c : s.clues)
            if (c.kind == K_FOLLOW && !c.against && c.weight == 4 && FollowMatch(c.text, v.follow, v.followR)) return true;
        return false;
    }

    static int Points(const Clue& c, const Options& opt) {
        return (c.weight == 4 ? opt.strong : c.weight == 2 ? opt.half : 1) * (c.against ? -1 : 1);
    }

    int Score(const Spelling& s, const View& v, const Options& opt, std::wstring* why) const {
        int strong = 0, half = 0, near1 = 0, bestP[3] = {}, worstP[3] = {}; // (places: right after, right before, the next clause)
        std::vector<std::pair<size_t, size_t>> used; // the words already counted (小学校 is not also 学校)
        auto take = [&](const std::wstring& w) {
            size_t len = 0;
            const size_t p = FindWord(v.text, w, len);
            if (p == std::wstring::npos) return false;
            for (const auto& u : used) if (p < u.second && u.first < p + len) return false;
            used.push_back({ p, p + len });
            return true;
        };
        auto note = [&](const std::wstring& w, int pt) { if (why) { *why += L" " + w + (pt >= 0 ? L"+" : L"") + std::to_wstring(pt); } };
        for (int pass = 0; pass < 2; ++pass) { // whole words first, then half words and scenes
            for (const Clue& c : s.clues) {
                if (c.kind == K_ANY || c.kind == K_SCENE) {
                    if (v.in->alone) continue;
                    if ((c.weight < 4 || c.kind == K_SCENE) != (pass == 1)) continue;
                    if (c.kind == K_SCENE) {
                        if (c.scene < 0 || (size_t)c.scene >= _scenes.size()) continue;
                        for (const std::wstring& w : _scenes[(size_t)c.scene]) {
                            if (w == s.text || !take(w)) continue;
                            half += opt.half;
                            note(L"@" + w, opt.half);
                        }
                    } else if (take(c.text)) {
                        const int pt = Points(c, opt);
                        (c.weight < 4 ? half : strong) += pt;
                        note(c.text, pt);
                    }
                    continue;
                }
                if (pass == 1) continue;
                bool hit = false;
                switch (c.kind) {
                    case K_FOLLOW: hit = FollowMatch(c.text, v.follow, v.followR); break;
                    case K_PREV:
                        hit = c.text == L"$" ? (v.before.empty() || IsPunct(v.before.back()))
                            : c.text == L"#" ? (!v.before.empty() && (IsKanji(v.before.back()) || IsKata(v.before.back())))
                            : (Ends(v.before, c.text) || (c.text.size() >= 2 && Ends(v.beforeR, c.text)));
                        break;
                    case K_NEXT: hit = Starts(v.in->nextClause, c.text) || Starts(v.in->nextClauseR, c.text); break;
                    case K_NEAR: hit = v.in->near1.find(c.text) != std::wstring::npos; break;
                    default: break;
                }
                if (!hit) continue;
                const int pt = c.kind == K_FOLLOW && c.weight == 4 && !c.against && c.text.size() >= 2 && IsHiraChar(c.text[0]) && !IsHira(c.text) ? opt.adjacent : Points(c, opt);
                if (c.kind == K_NEAR) { near1 += pt; note(L"~" + c.text, pt); continue; }
                const int w = c.kind == K_FOLLOW ? 0 : c.kind == K_PREV ? 1 : 2;
                if (pt > bestP[w]) { bestP[w] = pt; note(std::wstring(1, L"=<>"[w]) + c.text, pt); }
                if (pt < worstP[w]) { worstP[w] = pt; note(std::wstring(1, L"=<>"[w]) + c.text, pt); }
            }
        }
        if (strong > opt.capStrong) strong = opt.capStrong;
        if (half > opt.capHalf) half = opt.capHalf;
        int place = near1;
        for (int w = 0; w < 3; ++w) place += bestP[w] + worstP[w];
        // (bit 8) a na-adjective that is no noun takes no が / を / は / も / から / まで: 申告が, 扶養から
        if ((opt.bits & 8) && (s.flags & 4)) {
            const std::wstring& f = v.follow;
            for (std::wstring_view p : {L"が", L"を", L"は", L"も", L"から", L"まで", L"へ", L"より"})
                if (Starts(f, p)) { place -= 6; note(L"!na", -6); break; }
        }
        // ... and a noun of the model that takes no する does not stand before one (会則を|快晴する)
        if ((opt.bits & 8) && !(s.flags & (1 | 8)) && s.cost < 999 && SuruForm(v.follow) && !Starts(v.follow, L"でき")) { place -= 3; note(L"!する", -3); }
        return strong + half + place;
    }

    bool Try(const std::vector<Spelling>& group, const Spelling& x, const Input& in, const Options& opt, const std::wstring& head,
             const std::wstring& rest, const std::wstring& restR, const std::wstring& compR, const std::wstring& compE, bool compBefore,
             const KnownFn* known, std::wstring& out, std::wstring* why) const {
        View v;
        v.in = &in;
        v.text = in.prev + L"|" + (head.size() > 1 ? head + L"|" : std::wstring()) + rest + L"|" + in.next;
        v.follow = rest + in.next;
        v.followR = restR + in.nextR;
        v.before = in.prev + head;
        v.beforeR = in.prevR + head;
        const bool compound = !compE.empty();
        if (compound && !(opt.bits & 4)) return false;
        if (in.alone && (rest.empty() || !IsHiraChar(in.eff.back()))) return false; // a word typed on its own keeps the dictionary's order
        std::wstring wx, wbest;
        const int ex = Score(x, v, opt, why ? &wx : nullptr);
        int sx = x.base + ex + in.keep;
        const std::wstring curHead = head + x.text;
        const Spelling* best = nullptr;
        int bestS = -1000, bestE = 0;
        bool tie = false;
        for (const Spelling& y : group) {
            if (&y == &x || y.text == x.text || (y.flags & 8)) continue;
            if (!FollowOk(y.flags, rest) && !FollowClue(y, v)) continue;
            if ((y.flags & 16) && (compound || (!v.before.empty() && (IsKanji(v.before.back()) || IsKata(v.before.back()))))) continue;
            std::wstring wy;
            const int e = Score(y, v, opt, why ? &wy : nullptr) + (!in.want.empty() && in.want == head + y.text + rest ? opt.strong : 0);
            const int sy = y.base + e;
            if (sy > bestS) { best = &y; bestS = sy; bestE = e; tie = false; wbest = wy; }
            else if (sy == bestS) tie = true;
        }
        if (!best || tie || bestS < sx + opt.margin) return false;
        // How the switch is justified: evidence for the new spelling, or only its commonness / evidence against the old one.
        // (a bare particle alone, one point, is no evidence)
        const bool evidence = bestE >= opt.half;
        if (evidence ? !(opt.bits & 1) : !(opt.bits & 2) && ex >= 0) return false;
        // The base alone: not in a compound, not for a lone word, and only when the current spelling is simply what the model
        // likes best (when it is not, something in the sentence chose it) or no word of the model at all (夜な気).
        if (!evidence && (compound || in.alone || (x.cost > best->cost && !(x.flags & 32)))) return false;
        // ... nor a na-adjective in its own frame (影響は軽微だ, 快調に走る)
        if (!evidence && (x.flags & 4) && !rest.empty() && std::wstring_view(L"なにでださ").find(rest[0]) != std::wstring_view::npos) return false;
        if (IsHira(x.text) && !(opt.bits & 16)) return false;
        if (known && *known && (compound || !head.empty())) {
            const std::wstring cur = !compound ? head + x.text : compBefore ? compE + x.text : x.text + compE;
            const std::wstring neu = !compound ? head + best->text : compBefore ? compE + best->text : best->text + compE;
            const std::wstring r = compound ? compR : in.reading.substr(0, in.reading.size() - restR.size());
            if ((*known)(r, cur, false) && !(*known)(r, neu, true)) return false;
        }
        out = head + best->text + rest;
        if (why) *why = x.text + L"(" + std::to_wstring(sx) + wx + L")>" + best->text + L"(" + std::to_wstring(bestS) + wbest + L")";
        return true;
    }
};

} // namespace homonoun
