#pragma once
#include <cstdint>
#include <string>
#include <string_view>

// v1.2.10 (ADDY_TUNE learn1210): what the user chose from the candidate list, as a preference.
//
// Until v1.2.9 every committed clause was learned, also when the user had only accepted what was shown, and a learned clause
// was written that way in every later sentence, whatever stood around it: after a thousand typed sentences only 58 to 65 of
// 100 sentences came out right (93.9 without learning), and a wrong conversion committed once (かいぎの -> 懐疑の) came back for
// good. Now only a choice counts: the user turned down one spelling (`from`) and took another (`to`). Whenever the
// conversion would write the spelling that was turned down for the same reading, the chosen one takes its place.
namespace AddyLearn {

inline bool IsHira(wchar_t c) { return (c >= 0x3041 && c <= 0x3096) || c == L'ー'; }
inline bool IsKata(wchar_t c) { return (c >= 0x30A1 && c <= 0x30FA) || c == L'ー' || c == L'・'; }
inline bool IsKanji(wchar_t c) { return (c >= 0x4E00 && c <= 0x9FFF) || (c >= 0x3400 && c <= 0x4DBF) || (c >= 0xF900 && c <= 0xFAFF) || c == L'々' || c == L'〆' || c == L'ヶ'; }
inline bool AllHira(std::wstring_view s) { for (const wchar_t c : s) if (!IsHira(c)) return false; return !s.empty(); }
inline bool HasKanji(std::wstring_view s) { for (const wchar_t c : s) if (IsKanji(c)) return true; return false; }

// May a choice from the list be remembered? (A choice of the plain Hiragana is one too: 下さい -> ください.)
inline bool SafeChoice(const std::wstring& reading, const std::wstring& surface) {
    if (reading.empty() || reading.size() > 16 || surface.empty() || surface.size() > 24) return false;
    if (reading.size() == 1 && surface == reading) return false;
    for (const wchar_t c : reading) if (!IsHira(c)) return false;
    for (const wchar_t c : surface) if (c < 0x20 || (c >= 0xFF61 && c <= 0xFF9F)) return false; // (half-width Katakana: a one-time wish, F8)
    return true;
}

// What follows a person's name.
inline bool Honorific(std::wstring_view s) {
    for (const std::wstring_view w : {L"さん", L"さま", L"様", L"くん", L"君", L"ちゃん", L"氏", L"先生", L"先輩", L"部長", L"課長", L"係長", L"社長", L"店長", L"主任", L"選手", L"監督",
                                      L"教授", L"医師", L"議員", L"夫妻", L"一家", L"家", L"たち", L"達", L"せんせい", L"せんぱい", L"殿", L"本人", L"姉", L"兄", L"おば", L"おじ"})
        if (s.substr(0, w.size()) == w) return true;
    return false;
}

// The same word in other Kanji. The words around do not tell which of the two somebody likes.
inline bool Variant(std::wstring_view a, std::wstring_view b) {
    while (!a.empty() && !b.empty() && a.back() == b.back()) { a.remove_suffix(1); b.remove_suffix(1); }
    while (!a.empty() && !b.empty() && a.front() == b.front()) { a.remove_prefix(1); b.remove_prefix(1); }
    constexpr std::wstring_view kMonths = L"かヶヵカケ箇"; // 三か月, 三ヶ月
    if (a.size() == 1 && b.size() == 1 && kMonths.find(a[0]) != std::wstring_view::npos && kMonths.find(b[0]) != std::wstring_view::npos) return true;
    static constexpr std::wstring_view kPairs[][2] = {
        {L"卵", L"玉子"}, {L"寿司", L"鮨"}, {L"寿司", L"鮓"}, {L"十", L"充"}, {L"綺", L"奇"}, {L"思", L"想"}, {L"歳", L"才"}, {L"齢", L"令"}, {L"寂", L"淋"},
        {L"悲", L"哀"}, {L"会", L"逢"}, {L"喜", L"歓"}, {L"喜", L"悦"}, {L"楽", L"愉"}, {L"分か", L"解"}, {L"分か", L"判"}, {L"回", L"廻"}, {L"付", L"附"},
        {L"害", L"碍"}, {L"竜", L"龍"}, {L"他", L"外"}, {L"所", L"処"}, {L"良", L"好"}, {L"良", L"善"}, {L"燃", L"萌"}, {L"灯", L"燈"}, {L"煙草", L"莨"},
    };
    for (const auto& p : kPairs) if ((a == p[0] && b == p[1]) || (a == p[1] && b == p[0])) return true;
    return false;
}
// か月, ヶ所: what follows a numeral, itself without one. (NoKana: the numeral)
inline bool Counter(std::wstring_view s) { return s.size() >= 2 && std::wstring_view(L"かヶヵカケ箇").find(s[0]) != std::wstring_view::npos && IsKanji(s[1]); }
inline bool NoKana(std::wstring_view s) { for (const wchar_t c : s) if (IsHira(c) || IsKata(c)) return false; return !s.empty(); }
inline std::wstring KanjiOf(std::wstring_view s) { std::wstring k; for (const wchar_t c : s) if (IsKanji(c)) k += c; return k; }

// Two spellings of one word (子供 / 子ども, 引越し / 引っ越し, 出来る / できる, 卵 / 玉子), not two words that sound alike (会う / 合う)?
inline bool OneWord(std::wstring_view a, std::wstring_view b) {
    const std::wstring ka = KanjiOf(a), kb = KanjiOf(b);
    if (ka.empty() || kb.empty() || ka == kb || Variant(a, b)) return true;
    const std::wstring &s = ka.size() < kb.size() ? ka : kb, &l = ka.size() < kb.size() ? kb : ka;
    if (s.size() == l.size()) return false;
    size_t i = 0;
    for (const wchar_t c : l) if (i < s.size() && c == s[i]) ++i;
    return i == s.size();
}

// Could `text` be a way to write `reading`, as far as its Kana tell (齋籐 / さいとう, 申込み / もうしこみ; not お世話になっております / おせわ)?
// A Kanji stands for one Kana or more.
inline bool KanaFit(std::wstring_view reading, std::wstring_view text) {
    if (reading.size() > 62) return false;
    const uint64_t all = (uint64_t(2) << reading.size()) - 1;
    uint64_t at = 1; // bit i: the text so far can stand for the first i Kana
    for (const wchar_t t : text) {
        const wchar_t c = t >= 0x30A1 && t <= 0x30F6 ? (wchar_t)(t - 0x60) : t;
        uint64_t next = 0;
        if (IsKanji(t)) next = all & ~(((at & (~at + 1)) << 1) - 1);
        else if (IsHira(c)) { for (size_t i = 0; i < reading.size(); ++i) if ((at >> i & 1) && reading[i] == c) next |= uint64_t(2) << i; }
        if (!next) return false;
        at = next;
    }
    return at >> reading.size() & 1;
}
inline bool AllLatin(std::wstring_view s) { // Linux, GitHub Pages
    size_t letters = 0;
    for (const wchar_t c : s) {
        const bool a = (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z');
        if (!a && !(c >= L'0' && c <= L'9') && c != L' ' && c != L'-' && c != L'.') return false;
        letters += a;
    }
    return letters >= 2;
}

struct Prefer {
    std::wstring reading;   // without the ending the two spellings share: さいとう, か (描いた -> 書いた), あつ
    std::wstring from, to;  // 斎藤 -> 齋藤, 描 -> 書
    std::wstring ending;    // that ending (Kana): い
    bool inflects = false;  // another ending may follow: 描|きます
    bool name = false;      // a person's name: only where a name stands
    bool oneWord = false;   // OneWord(): the words around do not matter
    bool strict = false;    // the words around have to speak for it: verbs that sound alike, Kana that stand for several words
    bool bare = false;      // without the Kana at the end (受け付け -> 受付): only as a noun
    uint8_t group = 255;    // part of speech of the first word of `from` (MappedStatDict group; 255 = the model cannot write it)
    int64_t ts = 0;
};

}  // namespace AddyLearn
