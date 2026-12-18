// NumberPhrase.h — かなで打たれた「数詞 + 助数詞」の句を文の読みから見つける（C++17, header-only）
//
//   にじかん → 二時間 / じゅうくにち → 十九日 / よる はちじ → 八時 / ごかいにあがる → 五階 …
//
// 読みだけから判断する純粋関数。適合率を最優先にしてあり、数量だと言える文脈
// （左: 文頭・助詞・「やく/あと/もう/ごご…」、右: 助詞・「いじょう/くらい/まえ…」・よくある動詞）
// がそろわない句は返さない。同音の普通の語（誤解・日本・住人・一見・庭 …）と衝突する読みは、
// 助数詞ごとの手がかりがあるときだけ返す。
//
// 依存: <string> <string_view> <vector> のみ。UTF-16 の wchar_t。ソースは UTF-8（BOM なし）。
#pragma once
#include <string>
#include <string_view>
#include <vector>

namespace AddyNum {

struct Phrase {
    size_t begin;         // 文の読み（wstring）中の開始位置
    size_t end;           // 終了位置（排他的）。数詞 + 助数詞（+ 目/半/間/建て）だけ。後ろの助詞は含めない
    std::wstring kanji;   // 二時間 / 十九日 / 八時半 / 五階 / 三十八度五分 / 百五十個 …
    std::wstring arabic;  // 2時間 / 19日 / 8時半 / 5階 …（不自然なら空）
};

// v1.2.7: the num127 rules on/off (DictionaryEngine sets it from ADDY_TUNE num127; default on).
inline bool gNum127 = true;
// v1.2.8: the num128 rules, bit by bit (DictionaryEngine sets it from ADDY_TUNE num128; default all on).
//   1 a quantity suffix (以上 以内 以下 以降 未満 おき ぶり 置いて, a final ね) and a prefix (うち 丸々) stay with
//     the phrase, and a lone ご before it is 後 (AttachQuantitySuffixes, ApplyNumberPhrases)
//   2 the native numerals ひと / ふた before a unit noun (一駅, 一桁, ひと月)
//   4 a span followed by に + 一度 / N回 is a frequency (四年に一度); 一年に|十六日
//   8 households: 戸 in a sentence about power cuts / water cuts / damaged houses (約二万戸が停電)
//  16 counter cues and new counters (件 / 軒, 杯, 社, 号, 階, 棟, 話, 等, か所, 震度, 実質二千円, …たら十時, 任期は四年)
//  32 回 followed by する (三回します)
//  64 (Dictionary.h) Addy's bare に before を where the model reads 二 (シーズン二を)
// 256 (Dictionary.h) the rest of a clause cut by a phrase is segmented with the next clause (五羽|飼い始めました)
inline int gNum128 = 0x7fffffff;
// v1.2.9: the num129 rules, bit by bit (DictionaryEngine sets it from ADDY_TUNE num129; default all on; 0 = as v1.2.8).
//   1 weekdays: げつよう … にちよう (+ び) are a phrase of their own; かよう (通う・歌謡) only with a week word
//     (らいしゅうの・まいしゅう), another weekday in the list (かようかすいよう) or び / a time right after it
//   2 a native day count needs a cue on its right too where its reading starts a common word (ここの|カフェ)
//   4 いつか (五日) with a span cue: より…早い／遅れ, …から／まで as the subject's date, …前に
//   8 いっぱい: 一杯 for a drink / a measure (一杯どう, コップ一杯の), いっぱい (kana) for full / a lot (腹いっぱい)
//  16 counter cues: 一歳に達する, 十人で予約, あと一件, あと千字, 一階の喫煙所 (a facility noun after の)
//  32 counters: 勝 in a sports sentence (あと一勝), 一ドル百五十円, 二割五分, 一泊二食
//  64 (Dictionary.h ApplyNumberPhrases) more kana tails after a phrase (なら, になった), and a lone particle between
//     two phrases stays with the one before it (火曜か|木曜なら)
inline int gNum129 = 0x7fffffff;

namespace detail {

using SV = std::wstring_view;

// ------------------------------------------------------------------ 文字と照合の小道具
inline bool IsHira(wchar_t c) { return (c >= 0x3041 && c <= 0x3096) || c == 0x30FC; }
inline bool IsSmallOrLong(wchar_t c) {
    return c == L'ゃ' || c == L'ゅ' || c == L'ょ' || c == L'ぁ' || c == L'ぃ' || c == L'ぅ' || c == L'ぇ' ||
           c == L'ぉ' || c == L'っ' || c == L'ー';
}
inline bool At(SV s, size_t pos, SV w) {
    return pos <= s.size() && s.size() - pos >= w.size() && s.compare(pos, w.size(), w) == 0;
}
inline bool EndsAt(SV s, size_t pos, SV w) {
    return pos >= w.size() && pos <= s.size() && s.compare(pos - w.size(), w.size(), w) == 0;
}
// pat は「|」区切りの候補。pos から始まる最長の候補の長さ（なければ 0）
inline size_t MatchAny(SV s, size_t pos, const wchar_t* pat) {
    size_t best = 0;
    const wchar_t* p = pat;
    while (*p) {
        const wchar_t* q = p;
        while (*q && *q != L'|') ++q;
        const size_t len = static_cast<size_t>(q - p);
        if (len > best && pos <= s.size() && s.size() - pos >= len && s.compare(pos, len, p, len) == 0) best = len;
        p = *q ? q + 1 : q;
    }
    return best;
}
// pos で終わる最長の候補の長さ（なければ 0）
inline size_t EndsAny(SV s, size_t pos, const wchar_t* pat) {
    size_t best = 0;
    const wchar_t* p = pat;
    while (*p) {
        const wchar_t* q = p;
        while (*q && *q != L'|') ++q;
        const size_t len = static_cast<size_t>(q - p);
        if (len > best && pos >= len && pos <= s.size() && s.compare(pos - len, len, p, len) == 0) best = len;
        p = *q ? q + 1 : q;
    }
    return best;
}
// 文のどこか（[from, to) の範囲）に候補のどれかがあるか
inline bool HasAny(SV s, const wchar_t* pat, size_t from = 0, size_t to = static_cast<size_t>(-1)) {
    if (to > s.size()) to = s.size();
    if (from >= to) return false;
    const SV t = s.substr(from, to - from);
    const wchar_t* p = pat;
    while (*p) {
        const wchar_t* q = p;
        while (*q && *q != L'|') ++q;
        const size_t len = static_cast<size_t>(q - p);
        if (len && t.find(SV(p, len)) != SV::npos) return true;
        p = *q ? q + 1 : q;
    }
    return false;
}
inline bool IsEnd(SV s, size_t e) { return e >= s.size() || !IsHira(s[e]); }

// ------------------------------------------------------------------ かな数詞のパーサー
enum Form : unsigned char {
    F_ICHI, F_IT, F_NI, F_SAN, F_YON, F_YO, F_SHI, F_GO, F_ROKU, F_ROT, F_NANA, F_SHICHI,
    F_HACHI, F_HAT, F_KYUU, F_KU, F_JUU, F_JUT, F_HYAKU, F_HYAT, F_SEN, F_MAN
};
inline bool IsSokuon(Form f) { return f == F_IT || f == F_ROT || f == F_HAT || f == F_JUT || f == F_HYAT; }
inline bool IsFinalOnly(Form f) { return IsSokuon(f) || f == F_YO || f == F_SHI || f == F_KU; }

struct NumParse {
    size_t end;
    unsigned long long value;
    Form last;
    int morphs;   // 形態素の数（にじゅうご = 3）
    bool issen;   // 「いっせん」と読んだ
};

struct DigitTok { const wchar_t* y; unsigned v; Form f; };
inline const DigitTok kOnes[] = {
    {L"いち", 1, F_ICHI}, {L"いっ", 1, F_IT},   {L"に", 2, F_NI},     {L"さん", 3, F_SAN},
    {L"よん", 4, F_YON},  {L"よ", 4, F_YO},     {L"し", 4, F_SHI},    {L"ご", 5, F_GO},
    {L"ろく", 6, F_ROKU}, {L"ろっ", 6, F_ROT},  {L"なな", 7, F_NANA}, {L"しち", 7, F_SHICHI},
    {L"はち", 8, F_HACHI},{L"はっ", 8, F_HAT},  {L"きゅう", 9, F_KYUU},{L"く", 9, F_KU},
};
struct PrefTok { const wchar_t* y; unsigned v; };
inline const PrefTok kTenPref[] = {
    {L"", 1}, {L"に", 2}, {L"さん", 3}, {L"よん", 4}, {L"ご", 5}, {L"ろく", 6},
    {L"なな", 7}, {L"しち", 7}, {L"はち", 8}, {L"きゅう", 9},
};
inline const PrefTok kHundreds[] = {  // 末尾の「く」「っ」を除いた形
    {L"ひゃ", 1}, {L"にひゃ", 2}, {L"さんびゃ", 3}, {L"よんひゃ", 4}, {L"ごひゃ", 5},
    {L"ろっぴゃ", 6}, {L"ななひゃ", 7}, {L"はっぴゃ", 8}, {L"きゅうひゃ", 9},
};
inline const PrefTok kThousands[] = {
    {L"せん", 1}, {L"いっせん", 1}, {L"にせん", 2}, {L"さんぜん", 3}, {L"よんせん", 4}, {L"ごせん", 5},
    {L"ろくせん", 6}, {L"ななせん", 7}, {L"はっせん", 8}, {L"きゅうせん", 9},
};

// 1 万未満の数。stage: 0=千 1=百 2=十 3=一。途中までの読みもすべて out に積む。
inline void ParseBelow(SV s, size_t pos, int stage, unsigned long long val, int morphs, bool issen,
                       std::vector<NumParse>& out) {
    auto emit = [&](size_t end, unsigned long long v, Form f, int m, bool is, int nextStage) {
        if (end < s.size() && IsSmallOrLong(s[end])) return;  // にゅ… しゃ… ごー… は数詞ではない
        out.push_back(NumParse{end, v, f, m, is});
        if (!IsFinalOnly(f) && nextStage <= 3) ParseBelow(s, end, nextStage, v, m, is, out);
    };
    if (stage <= 0) {
        for (const auto& t : kThousands) {
            const SV y(t.y);
            if (At(s, pos, y)) emit(pos + y.size(), val + 1000ull * t.v, F_SEN, morphs + (t.v > 1 || y.size() > 2 ? 2 : 1),
                                    issen || (y.size() == 4 && t.v == 1), 1);
        }
    }
    if (stage <= 1) {
        for (const auto& t : kHundreds) {
            const SV y(t.y);
            if (!At(s, pos, y)) continue;
            const size_t p = pos + y.size();
            if (p < s.size() && s[p] == L'く') emit(p + 1, val + 100ull * t.v, F_HYAKU, morphs + (t.v > 1 ? 2 : 1), issen, 2);
            if (p < s.size() && s[p] == L'っ') emit(p + 1, val + 100ull * t.v, F_HYAT, morphs + (t.v > 1 ? 2 : 1), issen, 2);
        }
    }
    if (stage <= 2) {
        for (const auto& t : kTenPref) {
            const SV y(t.y);
            if (!At(s, pos, y)) continue;
            const size_t p = pos + y.size();
            if (At(s, p, L"じゅう")) emit(p + 3, val + 10ull * t.v, F_JUU, morphs + (t.v > 1 ? 2 : 1), issen, 3);
            if (At(s, p, L"じゅっ")) emit(p + 3, val + 10ull * t.v, F_JUT, morphs + (t.v > 1 ? 2 : 1), issen, 3);
            if (At(s, p, L"じっ")) emit(p + 2, val + 10ull * t.v, F_JUT, morphs + (t.v > 1 ? 2 : 1), issen, 3);
        }
    }
    for (const auto& t : kOnes) {
        const SV y(t.y);
        if (At(s, pos, y)) emit(pos + y.size(), val + t.v, t.f, morphs + 1, issen, 4);
    }
}

// pos から始まる数詞の読みをすべて（途中までのものも）返す。万まで。
inline void ParseNumerals(SV s, size_t pos, std::vector<NumParse>& out) {
    out.clear();
    ParseBelow(s, pos, 0, 0, 0, false, out);
    const size_t n = out.size();
    std::vector<NumParse> low;
    for (size_t k = 0; k < n; ++k) {
        const NumParse x = out[k];
        if (IsFinalOnly(x.last) || !At(s, x.end, L"まん")) continue;
        const size_t e = x.end + 2;
        if (e < s.size() && IsSmallOrLong(s[e])) continue;
        const NumParse m{e, x.value * 10000ull, F_MAN, x.morphs + 1, x.issen};
        out.push_back(m);
        low.clear();
        ParseBelow(s, e, 0, 0, 0, false, low);
        for (const auto& y : low) out.push_back(NumParse{y.end, m.value + y.value, y.last, m.morphs + y.morphs, m.issen});
    }
}

inline void AppendBelow10000(std::wstring& o, unsigned v, bool oneSen) {
    static const wchar_t* const d[] = {L"", L"一", L"二", L"三", L"四", L"五", L"六", L"七", L"八", L"九"};
    const unsigned a = v / 1000, b = v / 100 % 10, c = v / 10 % 10, e = v % 10;
    if (a) { if (a > 1 || oneSen) o += d[a]; o += L'千'; }
    if (b) { if (b > 1) o += d[b]; o += L'百'; }
    if (c) { if (c > 1) o += d[c]; o += L'十'; }
    if (e) o += d[e];
}
inline std::wstring ToKanji(unsigned long long v, bool issen) {
    std::wstring o;
    const unsigned man = static_cast<unsigned>(v / 10000ull % 10000ull), low = static_cast<unsigned>(v % 10000ull);
    if (man) { AppendBelow10000(o, man, issen); o += L'万'; }
    if (low) AppendBelow10000(o, low, false);
    return o;
}
inline std::wstring ToArabic(unsigned long long v) {
    if (v >= 10000ull && v % 10000ull == 0) return std::to_wstring(v / 10000ull) + L"万";
    return std::to_wstring(v);
}

// ------------------------------------------------------------------ 助数詞の表
enum Cls : unsigned char {
    P_PLAIN,  // 促音化しない（にん まい だい ど …）
    P_K,      // か行: いっ ろっ はっ じゅっ ひゃっ
    P_S,      // さ行: いっ はっ じゅっ
    P_T,      // た行: いっ はっ じゅっ
    P_HB,     // は行で「さん」のあとが濁音（ほん ひき はい）
    P_HP,     // は行で「さん」のあとが半濁音（ふん はく）
    P_LOAN,   // 外来語: 促音形もそのままの形も可（きろ せんち ぱーせんと）
};
enum : unsigned {
    A_YO = 1, A_SHI = 2, A_SHICHI = 4, A_KU = 8, NO_YON = 16, NO_NANA = 32, NO_KYUU = 64,
    F_ME = 128,     // 「め」（目）を続けられる
    F_HAN = 256,    // 「はん」（半）を続けられる
    ONLY_SAN = 512, // 「さん」のあとだけ（がい げん）
    F_NOWORD = 1024 // 助数詞の読みが単独の語として「に」のあとに立ちにくい（かげつ ぱーせんと …）
};
enum Kind : unsigned char {
    K_GEN, K_JI, K_JIKAN, K_FUN, K_NICHI, K_GATSU, K_NEN, K_SAI, K_NIN, K_MEI, K_KAI, K_KO, K_MAI, K_HON,
    K_DAI, K_TOU, K_WA, K_HAI, K_KEN, K_SHA, K_KOU, K_TEN, K_EN, K_DO, K_BAI, K_BAN, K_GOU, K_I, K_KYOKU,
    K_SHUU, K_JOU, K_LIMIT, K_HAKU, K_SHOKU, K_BU, K_HO, K_KUMI, K_DAIONLY, K_GYOU, K_REN, K_KAIKI, K_WARI,
    K_FREQUNIT,  // 週間・か月（「いっしゅうかんにいっかい」の左文脈用）
    K_HIN,       // 品（さんぴん）
    K_RENBARE    // 連（ガチャの じゅうれん）
};
struct Counter {
    const wchar_t* yomi;
    const wchar_t* kanji;
    Cls cls;
    unsigned flags;
    Kind kind;
    int lvl;  // 1 形態素の数詞のときに要る文脈の強さ（0 = 無条件 … 4 = 両側とも強い）
};
// 同じ先頭で長い読みを先に置く
inline const Counter kCounters[] = {
    {L"じかんめ", L"時間目", P_PLAIN, A_YO | A_SHICHI | A_KU | NO_YON | NO_KYUU, K_GEN, 1},
    {L"じかん", L"時間", P_PLAIN, A_YO | A_SHICHI | A_KU | NO_YON | NO_KYUU | F_HAN, K_JIKAN, 1},
    {L"じげんめ", L"時限目", P_PLAIN, A_YO | NO_YON, K_GEN, 1},
    {L"じ", L"時", P_PLAIN, A_YO | A_SHICHI | A_KU | NO_YON | NO_KYUU | F_HAN, K_JI, 3},
    {L"ふんかん", L"分間", P_HP, A_SHICHI | F_NOWORD, K_GEN, 0},
    {L"ふん", L"分", P_HP, A_SHICHI | F_HAN, K_FUN, 1},
    {L"びょうかん", L"秒間", P_PLAIN, F_NOWORD, K_GEN, 0},
    {L"びょう", L"秒", P_PLAIN, 0, K_GEN, 2},
    {L"にちかん", L"日間", P_PLAIN, A_SHICHI | A_KU | F_NOWORD, K_NICHI, 0},
    {L"にちめ", L"日目", P_PLAIN, A_SHICHI | A_KU | F_NOWORD, K_NICHI, 0},
    {L"にち", L"日", P_PLAIN, A_SHICHI | A_KU | F_HAN, K_NICHI, 0},
    {L"しゅうかん", L"週間", P_S, F_ME | F_HAN, K_FREQUNIT, 1},
    {L"しゅうねん", L"周年", P_S, F_NOWORD, K_GEN, 0},
    {L"しゅるい", L"種類", P_S, F_ME, K_GEN, 1},
    {L"しゅう", L"周", P_S, F_ME, K_SHUU, 4},
    {L"かげつかん", L"か月間", P_K, F_NOWORD, K_GEN, 0},
    {L"かげつ", L"か月", P_K, F_NOWORD | F_ME | F_HAN, K_FREQUNIT, 0},
    {L"がつ", L"月", P_PLAIN, A_SHI | A_SHICHI | A_KU | NO_NANA | NO_KYUU | F_NOWORD, K_GATSU, 0},
    {L"ねんかん", L"年間", P_PLAIN, A_YO | A_SHICHI | NO_YON, K_GEN, 1},
    {L"ねんせい", L"年生", P_PLAIN, A_YO | NO_YON, K_GEN, 2},
    {L"ねんめ", L"年目", P_PLAIN, A_YO | A_SHICHI | NO_YON | F_NOWORD, K_GEN, 0},
    {L"ねん", L"年", P_PLAIN, A_YO | A_SHICHI | NO_YON | F_HAN, K_NEN, 2},
    {L"さい", L"歳", P_S, F_HAN, K_SAI, 3},
    {L"せいき", L"世紀", P_S, 0, K_GEN, 1},
    {L"せたい", L"世帯", P_S, 0, K_GEN, 2},
    {L"にんぐみ", L"人組", P_PLAIN, A_YO | A_SHICHI | NO_YON | F_NOWORD, K_GEN, 0},
    {L"にんまえ", L"人前", P_PLAIN, A_YO | A_SHICHI | NO_YON | F_NOWORD, K_GEN, 1},
    {L"にんめ", L"人目", P_PLAIN, A_YO | A_SHICHI | NO_YON | F_NOWORD, K_GEN, 1},
    {L"にん", L"人", P_PLAIN, A_YO | A_SHICHI | A_KU | NO_YON, K_NIN, 2},
    {L"めい", L"名", P_PLAIN, 0, K_MEI, 3},
    {L"かしょ", L"か所", P_K, 0, K_GEN, 2},  // v1.2.8 (num128 bit 16): 一か所（gNum128 & 16 がないときは退ける）
    {L"かいだて", L"階建て", P_K, F_NOWORD, K_GEN, 0},
    {L"かいき", L"回忌", P_K, 0, K_KAIKI, 1},
    {L"かいめ", L"回目", P_K, F_NOWORD, K_GEN, 1},
    {L"かい", L"回", P_K, 0, K_KAI, 3},
    {L"がい", L"階", P_PLAIN, ONLY_SAN, K_KAI, 2},
    {L"こ", L"個", P_K, F_ME, K_KO, 2},
    {L"まい", L"枚", P_PLAIN, F_ME, K_MAI, 2},
    {L"ほん", L"本", P_HB, F_ME, K_HON, 2},
    {L"さつ", L"冊", P_S, F_ME, K_GEN, 1},
    {L"だんかい", L"段階", P_PLAIN, 0, K_GEN, 1},
    {L"だい", L"台", P_PLAIN, F_ME, K_DAI, 3},
    {L"ひき", L"匹", P_HB, F_ME, K_GEN, 1},
    {L"ひん", L"品", P_HP, F_ME, K_HIN, 4},
    {L"とう", L"頭", P_T, 0, K_TOU, 4},
    {L"むね", L"棟", P_PLAIN, 0, K_TOU, 4},  // v1.2.8: 住宅二棟（にむね）。判定は K_TOU の先頭
    {L"わり", L"割", P_PLAIN, A_SHICHI, K_WARI, 2},
    {L"わ", L"話", P_PLAIN, F_ME, K_WA, 4},
    {L"はい", L"杯", P_HB, F_ME, K_HAI, 3},
    {L"はく", L"泊", P_HP, 0, K_HAKU, 2},
    {L"けん", L"件", P_K, F_ME, K_KEN, 4},
    {L"しゃ", L"社", P_S, 0, K_SHA, 4},
    {L"こう", L"校", P_K, 0, K_KOU, 4},
    {L"てん", L"点", P_T, 0, K_TEN, 3},
    {L"えん", L"円", P_PLAIN, A_YO, K_EN, 2},
    {L"どめ", L"度目", P_PLAIN, A_SHICHI | F_NOWORD, K_GEN, 1},
    {L"どる", L"ドル", P_PLAIN, 0, K_GEN, 2},
    {L"ど", L"度", P_PLAIN, A_SHICHI, K_DO, 3},
    {L"ばい", L"倍", P_PLAIN, 0, K_BAI, 2},
    {L"ばんめ", L"番目", P_PLAIN, F_NOWORD, K_GEN, 0},
    {L"ばんせん", L"番線", P_PLAIN, F_NOWORD, K_GEN, 0},
    {L"ばんち", L"番地", P_PLAIN, F_NOWORD, K_GEN, 1},
    {L"ばん", L"番", P_PLAIN, 0, K_BAN, 3},
    {L"ごうしつ", L"号室", P_PLAIN, F_NOWORD, K_GEN, 0},
    {L"ごうしゃ", L"号車", P_PLAIN, F_NOWORD, K_GEN, 0},
    {L"ごうせん", L"号線", P_PLAIN, F_NOWORD, K_GEN, 1},
    {L"ごう", L"号", P_PLAIN, 0, K_GOU, 4},
    {L"い", L"位", P_PLAIN, 0, K_I, 4},
    {L"きろめーとる", L"キロメートル", P_LOAN, F_NOWORD, K_GEN, 0},
    {L"きろぐらむ", L"キログラム", P_LOAN, F_NOWORD, K_GEN, 0},
    {L"きろ", L"キロ", P_LOAN, 0, K_GEN, 1},
    {L"きょく", L"曲", P_K, F_ME, K_KYOKU, 4},
    {L"めーとる", L"メートル", P_PLAIN, F_NOWORD, K_GEN, 0},
    {L"せんちめーとる", L"センチメートル", P_LOAN, F_NOWORD, K_GEN, 0},
    {L"せんち", L"センチ", P_LOAN, F_NOWORD, K_GEN, 1},
    {L"みりめーとる", L"ミリメートル", P_PLAIN, F_NOWORD, K_GEN, 0},
    {L"みりりっとる", L"ミリリットル", P_PLAIN, F_NOWORD, K_GEN, 0},
    {L"みり", L"ミリ", P_PLAIN, F_NOWORD, K_GEN, 2},
    {L"ぐらむ", L"グラム", P_PLAIN, F_NOWORD, K_GEN, 0},
    {L"ぱーせんと", L"パーセント", P_LOAN, F_NOWORD, K_GEN, 0},
    {L"りっとる", L"リットル", P_PLAIN, F_NOWORD, K_GEN, 0},
    {L"ぺーじ", L"ページ", P_LOAN, F_ME, K_GEN, 0},
    {L"ぽいんと", L"ポイント", P_LOAN, 0, K_GEN, 0},
    {L"かろりー", L"カロリー", P_LOAN, 0, K_GEN, 0},
    {L"じょう", L"錠", P_PLAIN, 0, K_JOU, 4},
    {L"げんめ", L"限目", P_PLAIN, 0, K_GEN, 2},
    {L"げん", L"限", P_PLAIN, 0, K_LIMIT, 4},
    {L"ちょうめ", L"丁目", P_T, F_NOWORD, K_GEN, 0},
    {L"しょく", L"食", P_S, 0, K_SHOKU, 4},
    {L"もじ", L"文字", P_PLAIN, 0, K_GEN, 2},
    {L"ぶ", L"部", P_PLAIN, 0, K_BU, 4},
    {L"ほ", L"歩", P_HP, 0, K_HO, 3},
    {L"くみ", L"組", P_PLAIN, 0, K_KUMI, 4},
    {L"ぎょうめ", L"行目", P_PLAIN, F_NOWORD, K_GEN, 1},
    {L"ぎょう", L"行", P_PLAIN, 0, K_GYOU, 4},
    {L"れんしょう", L"連勝", P_PLAIN, F_NOWORD, K_REN, 1},
    {L"れんぱい", L"連敗", P_PLAIN, F_NOWORD, K_REN, 1},
    {L"れんきゅう", L"連休", P_PLAIN, F_NOWORD, K_REN, 1},
    {L"れんぱ", L"連覇", P_PLAIN, F_NOWORD, K_REN, 1},
    {L"れんぞく", L"連続", P_PLAIN, F_NOWORD, K_REN, 1},
    {L"れんせん", L"連戦", P_PLAIN, F_NOWORD, K_REN, 2},
    {L"れん", L"連", P_PLAIN, 0, K_RENBARE, 4},
    {L"おくえん", L"億円", P_PLAIN, F_NOWORD, K_GEN, 0},
    {L"ちょうえん", L"兆円", P_T, F_NOWORD, K_GEN, 0},
    {L"き", L"期", P_K, 0, K_DAIONLY, 4},
    {L"しょう", L"章", P_S, 0, K_DAIONLY, 4},
};

// 数詞の最後の形と助数詞の組み合わせが読みとして成り立つなら、助数詞の読みの長さを返す
inline size_t MatchCounter(SV s, size_t e, const NumParse& np, const Counter& c) {
    const Form f = np.last;
    if (f == F_YO && !(c.flags & A_YO)) return 0;
    if (f == F_SHI && !(c.flags & A_SHI)) return 0;
    if (f == F_SHICHI && !(c.flags & A_SHICHI)) return 0;
    if (f == F_KU && !(c.flags & A_KU)) return 0;
    if (f == F_YON && (c.flags & NO_YON)) return 0;
    if (f == F_NANA && (c.flags & NO_NANA)) return 0;
    if (f == F_KYUU && (c.flags & NO_KYUU)) return 0;
    if ((c.flags & ONLY_SAN) && f != F_SAN) return 0;
    const bool sok = IsSokuon(f);
    const SV y(c.yomi);
    size_t len = 0;
    switch (c.cls) {
        case P_PLAIN:
            if (sok) return 0;
            if (At(s, e, y)) len = y.size();
            break;
        case P_K:
            if (f == F_ICHI || f == F_ROKU || f == F_JUU || f == F_HYAKU) return 0;
            if (At(s, e, y)) len = y.size();
            break;
        case P_S:
        case P_T:
            if (f == F_ICHI || f == F_JUU || f == F_ROT || f == F_HYAT) return 0;
            if (At(s, e, y)) len = y.size();
            break;
        case P_LOAN:
            if (At(s, e, y)) len = y.size();
            break;
        case P_HB:
        case P_HP: {
            if (f == F_ICHI || f == F_JUU || f == F_HYAKU || f == F_ROKU) return 0;
            if (e >= s.size()) return 0;
            const wchar_t h = y[0];  // は ひ ふ へ ほ
            const wchar_t b = static_cast<wchar_t>(h + 1), p = static_cast<wchar_t>(h + 2);
            wchar_t want1 = h, want2 = 0;
            if (sok) want1 = p;
            else if (f == F_SAN) want1 = (c.cls == P_HB) ? b : p;
            else if (f == F_YON) { want1 = (c.cls == P_HB) ? h : p; if (c.cls == P_HP) want2 = h; }
            else if (f == F_SEN || f == F_MAN) want1 = (c.cls == P_HB) ? b : p;
            if (s[e] != want1 && !(want2 && s[e] == want2)) return 0;
            if (At(s, e + 1, y.substr(1))) len = y.size();
            break;
        }
    }
    if (!len) return 0;
    const size_t end = e + len;
    if (end < s.size() && IsSmallOrLong(s[end])) return 0;  // じ+ゅ、こ+っ（こっち）…
    if (y.size() >= 2 && y.back() == L'め' && !IsEnd(s, end) &&
        (!MatchAny(s, end, L"の|に|で|は|が|を|も|と|か|から|まで|だ|です|くらい|いこう|いじょう") ||
         MatchAny(s, end - 1, L"めがね|めもり|めもを|めもし|めもに|めだつ|めだっ|めだた|めだち|めだて|めだま|めで|めかに|めがで|めをだ")))
        return 0;  // いちばんめんどう・いちにちめがね
    return len;
}

// e から「数詞 + 分」が続くか（よじよんじゅっぷん → 四時四十分）
inline bool MinutesFollow(SV s, size_t e) {
    if (e >= s.size()) return false;
    std::vector<NumParse> tmp;
    ParseNumerals(s, e, tmp);
    for (const auto& c : kCounters) {
        if (SV(c.yomi) != L"ふん") continue;
        for (const auto& p : tmp) {
            if (p.value == 0 || p.value >= 60) continue;
            const size_t len = MatchCounter(s, p.end, p, c);
            if (len && (IsEnd(s, p.end + len) || !IsSmallOrLong(s[p.end + len]))) return true;
        }
        break;
    }
    return false;
}

// ------------------------------------------------------------------ 左文脈
struct Left {
    int ls = 0;          // 0 不明 / 1 助詞らしい / 2 文頭・「を」 / 3 数量を導く語・数詞句の直後
    bool bos = false;    // 文頭・記号の直後
    bool wo = false;     // 「を」の直後
    bool num = false;    // 直前が数詞句
    bool pre = false;    // 数量・時刻を導く語の直後
    bool sure = false;   // 次の「に」が助詞ではありえない
    bool prob = false;   // 次の「に」はたぶん助詞ではない（は/が/で/も/から/より/へ の直後）
    bool timeP = false;  // 時刻・日付を導く（あさ よる ごご きょうは らいげつの …）
    bool freqP = false;  // 頻度を導く（しゅう つきに いちにち …）
    bool qtyP = false;   // もう/あと/やく/けい …
    bool pplP = false;   // おとな こども …（「おとなにまい」）
    bool chuu = false;   // 「…じゅう」が「中」になりうる語の直後
    bool dai = false;    // 「だい」（第）の直後
    bool te = false;     // 「て」の直後
    bool freqDirect = false;  // しゅう/つき/いちにち… の直後（「に」をはさまない）
    int lastKind = -1;   // 直前の数詞句の助数詞
    bool list = false;   // 「三月と」「二時から」のように同じ種類の数詞句を並べた直後
};

inline bool Boundary(SV s, size_t pos) {  // pos の手前が語の切れ目らしいか
    if (pos == 0) return true;
    const wchar_t c = s[pos - 1];
    if (!IsHira(c)) return true;
    if (c == L'は' || c == L'を' || c == L'が' || c == L'で' || c == L'に' || c == L'も' || c == L'の' ||
        c == L'へ' || c == L'て')
        return true;
    return EndsAny(s, pos, L"だけ|から|まで|より|たら|って|けど|ので|なら|ても") != 0;
}

inline const wchar_t* const kTimeNB =
    L"ごご|ごぜん|ゆうがた|まいあさ|まいばん|こんや|こんばん|あした|きのう|よくあさ|よくじつ|とうじつ|ぜんじつ|"
    L"ようび|げつよう|かよう|すいよう|もくよう|きんよう|どよう|にちよう|へいじつ|しゅうまつ|みょうにち|ほんじつ|"
    L"さくや|ゆうべ|しんや|そうちょう|あけがた|まいにち|あさって|おととい|やかん|にっちゅう";
inline const wchar_t* const kTimeB = L"あさ|よる|ひる|あす|きょう|けさ|ばん|いま";
inline const wchar_t* const kTimeTopic =
    L"しゅうごう|かいし|かいぎ|しめきり|よやく|しゅっぱつ|まちあわせ|とうちゃく|しゅうりょう|かいてん|へいてん|"
    L"ちぇっくいん|ちぇっくあうと|もんげん|じかん|じこく|めんせつ|うちあわせ|じゅぎょう|しあい|ほうそう|はいしん|"
    L"かいじょう|かいえん|しゅうえん|きしょう|しゅうしん|ていじ|しぎょう|しゅうぎょう|うけつけ|らすとおーだー|"
    L"しゅっきん|たいきん|しゅっしゃ|たいしゃ|おむかえ|むかえ|でんしゃ|ばす|びん|しゅうでん|しはつ|あぽ|やくそく";
inline const wchar_t* const kDateWord =
    L"らいげつ|こんげつ|せんげつ|らいねん|ことし|きょねん|まいつき|まいげつ|まいとし|よくげつ|とうげつ|さくねん|れいねん|"
    L"へいねん|まいねん|よくねん";
inline const wchar_t* const kFreqNB =
    L"いちにち|まいにち|まいしゅう|まいつき|まいげつ|まいとし|まいかい|まいしょく|いっしゅうかん|いっかげつ|いちねん|"
    L"はんとし|はんにち|いちじかん|ふつか|みっか|すうねん|すうじつ";
inline const wchar_t* const kFreqB = L"しゅう|つき|ねん";
// 助詞「に」を取らない数量の前置き
inline const wchar_t* const kQtySureNB =
    L"ごうけい|ごうけいで|ぜんぶで|あわせて|およそ|たった|わずか|さいだいで|さいだい|さいてい|さいていでも|のこり|"
    L"くるまで|でんしゃで|ばすで|あるいて|とほで|じてんしゃで|ひこうきで|しんかんせんで|たくしーで|ちかてつで|ふねで|"
    L"ぜんいんで|みんなで|おおさじ|こさじ|さらに|すでに|せめて|さいしょの|さいごの|つぎの|まえの|ほかの|のこりの";
inline const wchar_t* const kQtySureB = L"やく|けい|とほ|ちく|かく|まる";
inline const wchar_t* const kQtyAdv =
    L"あと|ほぼ|まだ|やっと|ようやく|ちょうど|ほんの|すくなくとも|せいぜい|だいたい|おおくて|さいていでも|すでに|"
    L"これまでに|いままでに";
// 数量が直接続きやすい名詞（「に」は助詞でもありうる）
inline const wchar_t* const kQtyNounNB =
    L"へいきん|ひとり|ふたり|かぞく|ふうふ|おやこ|ていいん|じきゅう|にっきゅう|げっきゅう|やちん|きおん|しつおん|"
    L"たいおん|すいおん|おんど|たいじゅう|しんちょう|じそく|そうぎょう|かいぎょう|けっこん|にゅうしゃ|せつりつ|"
    L"そうりつ|さいこうきおん|さいていきおん|ねんれい|ざんだか|ごうけいきんがく|きんがく|ねだん|かかく|りょうきん|"
    L"うんちん|にゅうじょうりょう|さんかひ|かいひ|よさん|ひよう|こうつうひ|ていか|ぜいこみ|ぜいぬき|さいこう|"
    L"さいちょう|さいたん|ぜんちょう|ひょうこう|きょり|めんせき|ようりょう|じゅうりょう|おもさ|ながさ|たかさ|ふかさ|"
    L"はば|おくゆき|すうりょう|にんずう|こすう|だいすう|けんすう|かいすう|てんすう|とくてん|すこあ|じゅんい|"
    L"しぼうしゃ|けがにん|さんかしゃ|らいじょうしゃ|とうろくしゃ|おうぼしゃ|ごうかくしゃ|しゅっせきしゃ|けっせきしゃ|"
    L"ひがいしゃ|ふしょうしゃ|りようしゃ|ちか|ちょうえき|きんこ|しっこうゆうよ|げんこうようし|ちけっと|きっぷ|"
    L"しゃしん|おさら|たおる|こぴーようし|ちゅうがく|こうこう|しょうがく|しょうがっこう|ちゅうがっこう";
inline const wchar_t* const kPeopleNB =
    L"おとな|こども|しょうがくせい|ちゅうがくせい|こうこうせい|だいがくせい|がくせい|しょうにん|ようじ|しにあ|"
    L"だんし|じょし|だんせい|じょせい|いっぱん";
inline const wchar_t* const kChuuWord =
    L"きょう|こんしゅう|こんげつ|ことし|ほんじつ|あした|あす|いちにち|ひとばん|いちねん|せかい|にほん|からだ|へや|"
    L"いえ|まち|くに|そこら|こんや|なつやすみ|ふゆやすみ|はるやすみ|やすみ|きゅうじつ|しゅうまつ|こんねんど|"
    L"らいしゅう|らいげつ|らいねん|ひとなつ|ごぜん|ねん|がっこう|かいしゃ|しゃない|こうない|てんない|"
    L"ぜんこく|とない|けんない";

inline Left GetLeft(SV s, size_t i, size_t lastEnd, int lastKind) {
    Left L;
    if (i == 0 || !IsHira(s[i - 1])) { L.bos = L.sure = true; L.ls = 2; return L; }
    if (EndsAny(s, i, kChuuWord)) L.chuu = true;
    if (lastEnd == i) {
        L.num = L.sure = true; L.ls = 3; L.lastKind = lastKind;
        L.freqP = lastKind == K_NICHI || lastKind == K_JIKAN || lastKind == K_NEN || lastKind == K_FREQUNIT;
        return L;
    }
    if ((lastKind == K_JI || lastKind == K_GATSU) && lastEnd < i && i - lastEnd <= 3 && lastEnd > 0) {  // にじからさんじ・さんがつとしがつ
        const SV mid = s.substr(lastEnd, i - lastEnd);
        if (mid == L"から" || mid == L"と" || mid == L"か" || mid == L"や" || mid == L"または") {
            L.pre = L.timeP = L.sure = L.list = true; L.ls = 3; L.lastKind = lastKind; return L;
        }
    }
    const wchar_t c = s[i - 1];
    size_t n;
    // 数詞句 + の / に
    if (lastEnd + 1 == i && lastEnd > 0) {
        if (c == L'の') { L.pre = L.sure = L.timeP = true; L.ls = 3; L.lastKind = lastKind; return L; }
        if (c == L'に') { L.pre = L.sure = L.freqP = true; L.ls = 3; L.lastKind = lastKind; return L; }
    }
    if ((n = EndsAny(s, i, L"だい")) != 0 && Boundary(s, i - n) &&
        !(i >= 3 && s[i - 3] == L'に' && Boundary(s, i - 3))) {
        L.dai = L.pre = L.sure = true; L.ls = 3; return L;
    }
    // 時刻・日付
    if (EndsAny(s, i, kTimeNB) || ((n = EndsAny(s, i, kTimeB)) != 0 && Boundary(s, i - n))) {
        L.pre = L.timeP = true; L.ls = 3;
    }
    if (c == L'は' || c == L'の' || c == L'も') {
        const size_t j = i - 1;
        if (EndsAny(s, j, kTimeNB) || EndsAny(s, j, kTimeTopic) || ((n = EndsAny(s, j, kTimeB)) != 0 && Boundary(s, j - n))) {
            L.pre = L.timeP = true; L.ls = 3; L.sure = true;
        }
        if (c == L'の' && (EndsAny(s, j, kDateWord) || EndsAny(s, j, L"がつ"))) { L.pre = L.timeP = L.sure = true; L.ls = 3; }
    }
    if (EndsAny(s, i, kDateWord)) { L.pre = L.timeP = true; L.ls = 3; }
    // 頻度
    if (EndsAny(s, i, kFreqNB) || ((n = EndsAny(s, i, kFreqB)) != 0 && Boundary(s, i - n))) {
        L.pre = L.freqP = L.freqDirect = true; L.ls = 3;
        // 毎日・毎週 … は「に」を取らない（まいにちにひゃっかい = 毎日二百回）
        if (EndsAny(s, i, L"まいにち|まいしゅう|まいつき|まいげつ|まいとし|まいかい|まいしょく")) { L.freqDirect = false; L.sure = true; }
    }
    if (c == L'に') {
        const size_t j = i - 1;
        if (EndsAny(s, j, kFreqNB) || ((n = EndsAny(s, j, kFreqB)) != 0 && Boundary(s, j - n))) {
            L.pre = L.freqP = L.sure = true; L.ls = 3;
        }
    }
    // 数量
    if (EndsAny(s, i, kQtySureNB) || EndsAny(s, i, kQtyAdv) ||
        ((n = EndsAny(s, i, kQtySureB)) != 0 && Boundary(s, i - n) && !EndsAny(s, i, L"かがやく|はまる|をかく|がかく|でかく|にかく|てかく|もかく") &&
         !(EndsAt(s, i, L"はやく") && (i == 3 || !IsHira(s[i - 4])))) ||
        (EndsAt(s, i, L"もう") && !EndsAt(s, i, L"おもう"))) {
        L.pre = L.qtyP = true; L.ls = 3;
        L.sure = !EndsAny(s, i, L"あと|やく");  // あとに（後に）・やくに（役に）
    }
    // v1.2.8 (num128 bit 16): 実質・税込み・丸々 … の直後の「に」は数詞（じっしつにせんえん = 実質二千円）
    if ((gNum128 & 16) && EndsAny(s, i, L"じっしつ|ぜいこみ|ぜいぬき|そうがく|ごうけいきんがく|まるまる")) {
        L.pre = L.qtyP = L.sure = true; L.ls = 3;
    }
    if (EndsAny(s, i, kQtyNounNB)) { L.pre = true; L.ls = 3; }
    if ((c == L'は' || c == L'が') && EndsAny(s, i - 1, kQtyNounNB)) { L.pre = L.sure = true; L.ls = 3; }
    if (EndsAny(s, i, kPeopleNB)) { L.pre = L.pplP = true; L.ls = 3; }
    if (L.ls == 3) return L;
    if (c == L'を') { L.wo = L.sure = true; L.ls = 2; return L; }
    if (c == L'は' || c == L'が' || c == L'も' || c == L'へ' || EndsAt(s, i, L"から") || EndsAt(s, i, L"より")) {
        L.prob = true; L.ls = 1;
        if (EndsAny(s, i, L"こども|とも|ども|いも|くも|ちから|たより|えいが")) L.prob = false;
        return L;
    }
    if (c == L'で') { L.prob = !EndsAny(s, i, L"すで|まで|うで|そで"); L.ls = 1; return L; }
    if (c == L'て') {
        L.te = true; L.ls = 1;
        L.prob = !EndsAny(s, i, L"あいて|かって|おもて|はて|きって|やりて|かいて|うりて|ききて|そだて|たて|あて|って|して");
        return L;
    }
    if (EndsAny(s, i, L"たら|だら|ければ|ながら|のに")) { L.prob = true; L.ls = 1; return L; }
    if (c == L'の') {
        L.ls = 1;
        if (i >= 2) {
            const wchar_t b = s[i - 2];
            L.prob = !(b == L'く' || b == L'る' || b == L'う' || b == L'す' || b == L'つ' || b == L'ぬ' || b == L'む' || b == L'ぶ' ||
                       b == L'ぐ' || b == L'た' || b == L'だ' || b == L'い' || b == L'な' || b == L'そ' || b == L'こ' || b == L'あ' || b == L'ど');
        }
        return L;
    }
    if (c == L'と' || c == L'に' || c == L'や' || EndsAt(s, i, L"って") || EndsAt(s, i, L"だけ")) { L.ls = 1; return L; }
    return L;
}

// ------------------------------------------------------------------ 右文脈
inline const wchar_t* const kSuffix3 =
    L"いじょう|いない|みまん|くらい|ぐらい|ほど|ずつ|ぶり|だけ|ていど|ぜんご|あまり|ちかく|まえ|ぶん|ちょうど|"
    L"をこえ|をこす|をうわまわ|をしたまわ|をきっ|にたっ|にのぼ|いこう|はんまえ|たらず|おおい|おおく|すくな|ふえ|へっ|"
    L"ふやし|へらし";
inline const wchar_t* const kVerbQ =
    L"かっ|かう|かいま|かいに|たべ|のん|のむ|のみ|つか|いれ|もっ|もら|あげ|あり|ある|あっ|いる|いま|いた|くださ|おねが|おぼえ|"
    L"とっ|とる|とり|のこっ|のこり|のこる|のこし|のこす|つく|えら|ひろ|ならべ|わっ|ちゅうもん|やく|やい|たく|たいて|たいた|ゆで|むし|まつ|まっ|まち|かか|"
    L"かけ|かり|かし|よん|よむ|みた|みる|みつ|いく|いっ|いき|きた|すぎ|たっ|たつ|へっ|へる|ふえ|のび|ちぢ|やせ|"
    L"ふと|さが|あが|はし|あるい|あるく|およ|ねむ|ねた|ねる|はたら|つとめ|すん|すむ|かよ|べんきょう|れんしゅう|"
    L"つづ|やす|おく|とど|たり|ひつよう|よやく|ようい|でき|やっ|やる|うけ|おこな|くりかえ|まちが|はなし|ならん|"
    L"ならぶ|あそ|あたため|ひや|ねか|まぜ|にる|にこ|にた|おし|おす|ふやし|へらし|そだ|うまれ|しか|さんか|"
    L"しゅっせき|とま|のば|おくれ|はやく|おそく|ながく|ねかせ|おい|つけ|ひた|さら|こえ|おち|のぼ|すす|もど|かえ|"
    L"てに|ちか|つよ|たか|ひく|おお|すく|やす";

// 0 不明 / 1 助詞・よくある動詞 / 2 文末・断定 / 3 数量の接尾（いじょう くらい まえ …）
inline int GetRight(SV s, size_t e) {
    if (IsEnd(s, e)) return 2;
    if (MatchAny(s, e, kSuffix3)) return 3;
    if (At(s, e, L"いか") && !At(s, e, L"いかが") && !At(s, e, L"いから") && !At(s, e, L"いかな") && !At(s, e, L"いかに")) return 3;
    if (At(s, e, L"しか") && !At(s, e, L"しかし") && !At(s, e, L"しかた") && !At(s, e, L"しかく") && !At(s, e, L"しかい")) return 3;
    if (At(s, e, L"おき") && (IsEnd(s, e + 2) || MatchAny(s, e + 2, L"に|で|の|だ"))) return 3;
    if (At(s, e, L"ごと") && (IsEnd(s, e + 2) || MatchAny(s, e + 2, L"に|で|の"))) return 3;
    if (At(s, e, L"ご") && (IsEnd(s, e + 1) || MatchAny(s, e + 1, L"に|の|は|から|まで|くらい|には|です|だ"))) return 3;
    if (MatchAny(s, e, L"です|でし|だっ|じゃ|であ|なの|なん|になっ|になる|になり|になれ")) return 2;
    if (s[e] == L'だ' && (IsEnd(s, e + 1) || MatchAny(s, e + 1, L"よ|ね|け|か|と|し|ろ|な"))) return 2;
    if (MatchAny(s, e, L"から|まで")) return 2;
    const wchar_t c = s[e];
    const wchar_t d = e + 1 < s.size() ? s[e + 1] : L'\0';
    bool part = false;
    if (c == L'の') part = !((d == L'う' && !MatchAny(s, e, L"のうち|のうえ|のうしろ|のうわさ|のうた|のうみ|のうま|のうで|のうごき|のうれ")) || d == L'ん');
    else if (c == L'と') part = !(d == L'う' || d == L'っ');
    else if (c == L'は') part = !(d == L'ん' || d == L'っ' || d == L'い');
    else if (c == L'が') part = !(d == L'ん' || d == L'っ');
    else if (c == L'で') part = d != L'ん';
    else if (c == L'に') part = !(d == L'ん' || d == L'っ' || d == L'ゅ');
    else if (c == L'も') part = !(d == L'ん' || d == L'っ' || d == L'う');
    else if (c == L'を' || c == L'へ') part = true;
    else if (c == L'や') part = !(d == L'っ' || d == L'る' || d == L'す' || d == L'く');
    else if (c == L'か') part = IsEnd(s, e + 1) || d == L'な' || d == L'も' || d == L'ら';
    else if (MatchAny(s, e, L"って|より|なら")) part = true;
    if (part) return 1;
    return MatchAny(s, e, kVerbQ) ? 1 : 0;
}
inline bool IsBareParticle(SV s, size_t e) {  // 名詞としての用法を示す助詞（…が …を …は …も …に …と）
    if (e >= s.size()) return false;
    const wchar_t c = s[e];
    if (c == L'が' || c == L'を' || c == L'は' || c == L'に' || c == L'と' || c == L'へ') return GetRight(s, e) == 1;
    return false;
}

// 「はん」（半）・「め」（目）が助数詞のあとに続くか
inline size_t HanLen(SV s, size_t e) {
    if (!At(s, e, L"はん")) return 0;
    const size_t p = e + 2;
    if (IsEnd(s, p)) return 2;
    if (IsSmallOrLong(s[p])) return 0;
    if (MatchAny(s, p, L"ごろ|すぎ")) return 2;
    if (MatchAny(s, p, L"とし|とう|がく|がわ|かい|かく|かん|かげ|かち|こ|き|け|たい|ばい|せい|ぶん|だん|い|そ|ざ|ど|ぱ|ず|じ|ら|し|え|お|て|な|げ|にん|のう")) {
        if (!MatchAny(s, p, L"いじょう|いない|いか")) return 0;
    }
    return GetRight(s, p) >= 1 ? 2 : 0;
}
inline size_t MeLen(SV s, size_t e) {
    if (!At(s, e, L"め")) return 0;
    if (MatchAny(s, e, L"めがね|めもり|めもを|めもし|めもに|めにゅ|めだつ|めだっ|めだた|めだち|めだて|めだま|めで|めかに|めがで|めをだ")) return 0;  // 眼鏡・メモ・芽が出る
    return (IsEnd(s, e + 1) || MatchAny(s, e + 1, L"の|に|で|は|が|を|も|と|か|から|まで|だ|です|くらい|いこう|いじょう")) ? 1 : 0;
}

inline bool Lv(int level, int ls, int rs) {
    switch (level) {
        case 0: return true;
        case 1: return ls + rs >= 1;
        case 2: return rs >= 3 || ls >= 3 || (ls >= 1 && rs >= 1);
        case 3: return ls >= 1 && ls + rs >= 4;
        case 4: return ls >= 2 && rs >= 2 && ls + rs >= 5;
        default: return false;
    }
}

// ------------------------------------------------------------------ 候補と判定
struct Cand {
    size_t begin, numEnd, end;
    NumParse np;
    const Counter* c;
    bool single;    // 数詞が 1 形態素
    bool singleNi;  // 数詞が「に」だけ
    bool niHead;    // 数詞が「に」で始まり、さらに続く（にじゅう… にせん…）
};
enum Verdict { V_REJECT, V_ACCEPT, V_SKIP, V_PARTICLE };
struct Decision {
    Verdict v = V_REJECT;
    const wchar_t* kanji = nullptr;  // 助数詞の表記（表と違うとき）
    bool noArabic = false;
    bool dai = false;                // 「だい」（第）を句に含める
};

inline const wchar_t* const kDrinkCue =
    L"のむ|のん|のみ|のも|びーる|さけ|こーひー|おちゃ|みず|ごはん|おかわり|たべ|こっぷ|ぐらす|ちゃわん|わいん|"
    L"じゅーす|ぎゅうにゅう|すーぷ|みそしる|らーめん|どんぶり|かっぷ|じょっき|おゆ|こうちゃ|やさい|しょうちゅう";
inline const wchar_t* const kContainer = L"こっぷ|かっぷ|ぐらす|ちゃわん|じょっき|おおさじ|こさじ|すぷーん|ばけつ|おわん|どんぶり";
inline const wchar_t* const kFloorR =
    L"のかいぎしつ|のへや|のまど|のふろあ|のうりば|のしちょうかくしつ|のきょうしつ|のといれ|のろびー|のじむしょ|"
    L"のしょくどう|のべらんだ|のろうか|のおく|のかどべや|のうけつけ|のれすとらん|のかふぇ|のほーる|のおてあらい|"
    L"のばいてん|のてんじ|のせき|のじゅうにん|のだいかいぎしつ|のしょうかいぎしつ|のおうせつしつ|のきゅうとうしつ|"
    L"のげんかん|のてらす|のばるこにー|のこしつ|のしんしつ|のこどもべや|のわしつ|のようしつ|のりびんぐ|のぶっけん|"
    L"のたかさ|のおんがくしつ|のりかしつ|のとしょしつ|のしょくいんしつ|のほけんしつ|のびょうしつ|のまちあいしつ|"
    L"のかいじょう|のきっさ|のしょてん|のほんや|のみせ|のいりぐち|のでぐち|のつうろ|のえれべーたー|のかいだん|"
    L"にあが|にのぼ|におり|にすん|にすむ|にすみ|にうつ|にある|にあり|にあっ|にいる|にいま|にいて|においで|"
    L"におこし|にもど|にあつま|にはこ|にあんない|にむか|につい|につき|につく|にとま|にいく|にいっ|にいき|にきて|"
    L"にくる|にひっこ|にかけあが|にせっち|におい|におく|におあが|にまい|へあが|へいく|へおこし|へどうぞ|へむか|"
    L"へおり|へうつ|まであが|までのぼ|までかいだん|までえれべーたー|からお|からとびお|からみえ|からなが|からのなが|"
    L"からのけしき|でおり|でおち|でねて|でねる|でねた|でまって|でおまち|でうけつけ|でございます|がうけつけ|"
    L"がかいぎしつ|がじむしょ|がうりば|がれすとらん|ぶぶん|たて|べや|ふろあ";
inline const wchar_t* const kFloorTopic =
    L"うけつけは|せきは|へやは|うりばは|かいぎしつは|といれは|じむしょは|ばしょは|しょくどうは|おてあらいは|"
    L"かいじょうは|ふろんとは|れじは|まどぐちは|きょうしつは|じたくは|うちは|いえは|ろびーは|てんじは|しつは|"
    L"うけつけなら|といれなら|ちか";
inline const wchar_t* const kBuilding =
    L"びる|まんしょん|たてもの|でぱーと|ほてる|あぱーと|びょういん|こうしゃ|しゃおく|ほんかん|べっかん|しんかん|"
    L"えれべーたー|えすかれーたー|かいだん|としょかん|やくしょ|たわー|ちか|おくじょう|かいぎしつ|ふろあ";
inline const wchar_t* const kTimesR =
    L"も|しか|だけ|ほど|くらい|ぐらい|いじょう|れんぞく|ずつ|みた|みて|みる|いった|いって|やった|やって|やる|"
    L"やり|うけ|かよ|のん|のむ|のみ|かけ|くりかえ|まちが|おこな|あっ|あう|ためし|きい|よん|よみ|おし|まわ|"
    L"おとずれ|たずね|ほうもん|さんか|しゅっせき|けっせき|ちこく|しっぱい|とうせん|ゆうしょう|じっし|ちょうせん|"
    L"うが|はみが|こうしん|かくにん|ちぇっく|あそ|とお|きた|きて|たべ|ねた|ねて|うた|おど|はしっ|はしる|はしり|およ|とん|ない|"
    L"わら|つか|ふっ|なっ|なら|たたい|たたく|ころ|ひっこ|てんしょく|にゅういん|じゅけん|はたって|はそうじ|"
    L"はかなら|はみ|はやっ|はいっ|のじょぎんぐ|のれんしゅう|のじゅぎょう|のしけん|のめんせつ|のしょくじ|"
    L"のふくよう|のとうよ|のうちあわせ|のてんけん|のれっすん|のとれーにんぐ|のきんとれ|のうんどう|のさんぽ|"
    L"のそうじ|のせんたく|のつういん|のこうしん|のはいしん|のぺーす|のわりあい|のひんど|のしはらい|のぶんかつ|"
    L"ぶん|ばらい|でおぼえ|でわか|でせいこう|でごうかく|でおわ|でじゅうぶん|ですむ|ですみ|できまっ|できめ|にわけ|"
    L"めんせつ|たいかい|じむ|せんたく|そうじ|うんどう|さんぽ|かいぎ|うちあわせ|れっすん";
inline const wchar_t* const kTimesRStrict = L"れんぞく|しか|ずつ|いじょう|ほど|くらい|ぐらい|だけ|ぶん";

inline Decision Decide(SV s, const Cand& cd, const Left& L) {
    Decision D;
    const Counter& c = *cd.c;
    const size_t e = cd.end;
    const unsigned long long v = cd.np.value;
    const Form f = cd.np.last;
    int rs = GetRight(s, e);
    if ((c.flags & F_HAN) && HanLen(s, e)) rs = 3;
    if ((c.flags & F_ME) && MeLen(s, e)) rs = 3;
    // v1.2.9 (num129 bit 32): 二割五分（打率・割増の 割 + 分）
    if ((gNum129 & 32) && c.kind == K_WARI && rs == 0 && MatchAny(s, e, L"いちぶ|にぶ|さんぶ|よんぶ|ごぶ|ろくぶ|ななぶ|しちぶ|はちぶ|きゅうぶ")) rs = 3;
    // v1.2.8 (num128 bit 4): a span + に + 一度 / N回 is a frequency (よねんにいちど = 四年に一度, みっかにいっかい)
    if ((gNum128 & 4) && At(s, e, L"に") &&
        (c.kind == K_NEN || c.kind == K_NICHI || c.kind == K_JIKAN || c.kind == K_FUN || c.kind == K_FREQUNIT) &&
        MatchAny(s, e + 1, L"いちど|いっかい|にど|にかい|さんど|さんかい|いっぺん|なんど|なんかい"))
        rs = 3;
    const int ls = L.ls;
    const bool single = cd.single;
    auto accept = [&](const wchar_t* k = nullptr) { D.v = V_ACCEPT; D.kanji = k; return D; };
    auto reject = [&]() { D.v = V_REJECT; return D; };
    auto skip = [&]() { D.v = V_SKIP; return D; };

    if (c.lvl >= 9) return reject();
    // v1.2.8: the counters か所 and 棟（むね） exist only with num128 bit 16
    if (((c.yomi[0] == L'か' && c.yomi[1] == L'し') || (c.kind == K_TOU && c.yomi[0] == L'む')) && (!(gNum128 & 16) || L.dai)) return reject();

    // ---- 第…
    if (L.dai) {
        const wchar_t* k = nullptr;
        switch (c.kind) {
            case K_KAI: if (c.yomi[0] == L'か') k = L"回"; break;
            case K_SHUU: k = L"週"; break;
            case K_JOU: k = L"条"; break;
            case K_DAIONLY: k = c.kanji; break;
            case K_WA: k = L"話"; break;
            case K_GOU: k = L"号"; break;
            case K_I: k = L"位"; break;
            case K_BU: k = L"部"; break;
            default: break;
        }
        if (!k || v > 999) return skip();
        if (rs == 0 && !(c.kind == K_KAI && MatchAny(s, e, L"かいぎ|たいかい|そうかい|こうえん|ていれい|いいんかい|せんきょ|こうぎ|じゅぎょう|しけん|"
                                                             L"めんせつ|ほうそう|けんしゅう|せみなー|こうざ|べんきょうかい|うちあわせ|みーてぃんぐ|ていき")))
            return skip();
        if (c.kind == K_KAI && MatchAny(s, e, L"ぎ|しゃ|けい|だん|じょう|はつ|がん|ぜん|がい|ほう|とう|せつ|いん|かく")) return skip();
        if (c.kind == K_WA && MatchAny(s, e, L"た|か|り|れ|ら")) return skip();
        if (c.kind == K_DAIONLY && c.yomi[0] == L'き' && !IsEnd(s, e) && !MatchAny(s, e, L"の|は|が|を|に|で|も|と")) return skip();
        D.dai = true;
        return accept(k);
    }
    if (c.kind == K_DAIONLY) {
        // 期: 「にきぶり」「さんきれんぞく」だけ
        if (c.yomi[0] == L'き' && MatchAny(s, e, L"ぶり|れんぞく") && (single ? ls >= 1 : true) && f != F_IT && f != F_GO && f != F_KYUU) return accept();
        // v1.2.9 (num129 bit 32): wins in a sports sentence (あと一勝, 十勝を挙げた; 一生懸命・一章 are not)
        if ((gNum129 & 32) && c.yomi[0] == L'し' && v <= 999 && ls >= 1 &&
            HasAny(s, L"ゆうしょう|しあい|しょうはい|とうしゅ|ちーむ|りーぐ|せんしゅ|しーずん|やきゅう|さっかー|すもう|たいかい|れんぱい|まけこし|かちこし|ぷれーおふ|とーなめんと") &&
            (IsEnd(s, e) || MatchAny(s, e, L"を|で|め|が|は|も|、|すれば|したら|まで|に|と|ずつ|いじょう|ぶん")) &&
            !MatchAny(s, e, L"けん|もの|にいちど|でいちど|のうち|がい|をかけ|をささげ|のおね|のおもいで|のたから"))
            return accept(L"勝");
        return reject();
    }

    // ---- 「じゅう」= 中
    if (L.chuu && !L.timeP && cd.np.morphs <= 2 && At(s, cd.begin, L"じゅう")) {
        if (c.kind == K_JIKAN && v == 10 && !IsBareParticle(s, e) && rs <= 1 && !At(s, e, L"の")) { /* 一日十時間勉強した */ }
        else return skip();
    } else if (L.chuu && L.timeP && At(s, cd.begin, L"じゅうに") && c.kind != K_JI && c.kind != K_GATSU && c.kind != K_NICHI) {
        return skip();  // きょうじゅうに…
    }

    // ---- 「に」の扱い
    if (cd.singleNi) {
        const bool noword = (c.flags & F_NOWORD) != 0;
        if (L.pplP && c.kind != K_MAI && c.kind != K_MEI) return reject();
        // しょかいにわりびきになります（初回二割引き）。「会員に割引」のような人の語のあとは助詞
        if (c.kind == K_WARI && !L.sure && At(s, e, L"びき") &&
            (MatchAny(s, e + 2, L"になり|になる|になっ|です|でした") || (At(s, e + 2, L"だ") && IsEnd(s, e + 3))) &&
            !EndsAny(s, cd.begin, L"かいいん|がくせい|こども|しにあ|おとな|かた|きゃく|ひと|ようじ|せい|じょせい|だんせい|しゃいん|いっしょ|ほんとう|じっさい|とく|さら|すで|べつ|かり|ほか|"
                                  L"めんばー|ゆーざー|ねんぱい|しょうがい|かぞく|みなさま|みなさん|ぜんいん|たいしょう|ほうじん|"
                                  L"まつ|ちゅう|び|じき|きかん|しーずん|せーる|ねんし|なつ|ふゆ|はる|あき|やすみ|どにち|しゅうまつ|へいじつ|あさ|よる|ひる|ゆうがた") &&
            !EndsAny(s, cd.begin, kTimeNB) && !EndsAny(s, cd.begin, kDateWord))
            return accept();
        // こめにごう（米二合）
        if (c.kind == K_GOU && EndsAny(s, cd.begin, L"こめ|おこめ|もちごめ|げんまい|はくまい|むせんまい") &&
            (IsEnd(s, e) || MatchAny(s, e, L"に|を|ぶん|で|と|、|は|も|の")) && !MatchAny(s, e, L"にゅう|のう|もう|ので|には"))
            return accept(L"合");
        // れいかにどまでさがった（零下二度）
        if (c.kind == K_DO && EndsAny(s, cd.begin, L"れいか|ひょうてんか|まいなす") &&
            MatchAny(s, e, L"まで|に|を|から|いか|ちか|くらい|ほど|あが|さが|だ|です|でし|の") && !MatchAny(s, e, L"のう|のん|にん|にち"))
            return accept();
        // しょくごににじょうのむ（食後に二錠飲む）
        if (c.kind == K_JOU && cd.np.value == 2 &&
            EndsAny(s, cd.begin, L"しょくごに|しょくぜんに|しょっかんに|ねるまえに|あさばんに|いちどに|いっかいに|いちにちに") &&
            MatchAny(s, e, L"のむ|のん|のみ|のま|ずつ|をのむ|をのん|をのみ|ふくよう"))
            return accept();
        if (L.sure || L.freqDirect) { /* 助詞ではない */ }
        else if (L.pplP) { /* おとなにまい */ }
        else if (L.prob || L.pre) {
            if (!noword && c.kind != K_KAI && c.kind != K_JI && IsBareParticle(s, e)) return reject();
            if (!noword && rs == 0 && c.kind != K_HAKU && c.kind != K_JIKAN && c.kind != K_KEN) return reject();
        } else if (c.kind == K_HAI && EndsAny(s, cd.begin, kContainer) && MatchAny(s, e, L"の|ぶん|ほど|くらい|ずつ|を")) {
            return accept();  // こっぷにはいのみず
        } else if ((gNum128 & 16) && c.kind == K_HAI && s[cd.numEnd] == L'は' &&
                   EndsAny(s, cd.begin, L"びーる|わいん|にほんしゅ|こーひー|こうちゃ|じゅーす|はいぼーる|さわー|かくてる|しょうちゅう|ぎゅうにゅう") &&
                   MatchAny(s, e, L"で|の|ぶん|ほど|くらい|ずつ|を|も|のん|のみ|のむ|だけ")) {
            return accept();  // v1.2.8: びーるにはいで（ビール二杯で）
        } else if ((gNum128 & 16) && c.kind == K_TOU && c.yomi[0] == L'む') {
            /* じゅうたくにむねが（住宅二棟が）: K_TOU が両側の手がかりで決める */
        } else if (noword && rs >= 1 && c.kind == K_GEN) {
            /* にかげつぶん にぱーせんと … */
        } else {
            return reject();
        }
    } else if (cd.niHead) {
        // v1.2.8 (num128 bit 4): 一年に|十六日 (a year is not followed by 二十…日; dates go 年 → 月 → 日)
        if ((gNum128 & 4) && L.num && L.lastKind == K_NEN && c.kind == K_NICHI) { D.v = V_PARTICLE; return D; }
        if (L.sure) { /* 二十… */ }
        else if (L.freqDirect && c.kind != K_NICHI) { D.v = V_PARTICLE; return D; }  // つきにせんえん: に は助詞、せんえん を次の位置で見る
        else if (EndsAt(s, cd.begin, L"まで")) return skip();
        else if (L.prob || L.pre) { /* 二十… */ }
        else if (cd.begin > 1 && s[cd.begin - 1] == L'の') {
            const wchar_t b = s[cd.begin - 2];
            if (b == L'く' || b == L'る' || b == L'う' || b == L'す' || b == L'つ' || b == L'ぬ' || b == L'む' || b == L'ぶ' ||
                b == L'ぐ' || b == L'た' || b == L'だ' || b == L'い' || b == L'な')
                return skip();  // いくのに十分かかる
        } else if (L.ls == 1 && !L.te) { /* で・と・や など */ if (EndsAny(s, cd.begin, L"すで|うで|そで")) return skip(); }
        else {
            // 名詞 + に + 十…: 時を表す名詞や「に」を取る動詞があれば助詞。分からなければ句を返さない
            if (EndsAny(s, cd.begin, L"やすみ|きゅうけい|あいだ|うち|まえ|あと|とき|ちゅう|かえり|いき|あいま|すきま|"
                                     L"じっさい|ほんとう|いっき|いっしょ|とくべつ|べつ|ほか|さら|すで|かり") ||
                MatchAny(s, e, L"つとめ|すん|すみ|すむ|かよ|いま|いる|いた|たいざい|とま|ざいせき|しょぞく")) {
                D.v = V_PARTICLE;
                return D;
            }
            // 場所 + に + 十二時（ひがしぐちにじゅうにじね = 東口に十二時ね）
            if (c.kind == K_JI && EndsAny(s, cd.begin, L"ぐち|えきまえ|かいさつ|かいさつまえ|ろびー|ひろば|ほーむ|げんかん|いりぐち|でぐち|"
                                                       L"かいじょう|まどぐち|うけつけ|ここ|そこ|あそこ|いつものところ")) {
                D.v = V_PARTICLE;
                return D;
            }
            // 名詞 + に + せんまん…（ろうごにせんまんえん = 老後二千万円）: 「千万」をいっせんまんと言わない形は二千万と読む
            const bool senman = At(s, cd.begin + 1, L"せんまん") && c.kind == K_EN;
            // 材料 + に + 百グラム（うすぎりにひゃくぐらむ = 薄切り二百グラム）: 分量を並べる書き方
            const bool recipe = (c.flags & F_NOWORD) && c.kanji[0] >= 0x30A0 && c.kanji[0] <= 0x30FF &&
                                (IsEnd(s, e) || MatchAny(s, e, L"、|を|ずつ|と|くらい|ほど|をいれ|をくわえ|をよう")) &&
                                EndsAny(s, cd.begin, L"うすぎり|こまぎれ|ひきにく|ぶたにく|ぎゅうにく|とりにく|むねにく|ももにく|ばらにく|"
                                                     L"こむぎこ|かたくりこ|ぱんこ|さとう|ぐらにゅーとう|ばたー|ぎゅうにゅう|なまくりーむ|"
                                                     L"ぱすた|すぱげってぃ|ごはん|だいず|あずき|ちーず|よーぐると|ぶたばら|ぎゅうばら|"
                                                     L"きゃべつ|たまねぎ|じゃがいも|にんじん|とうふ|ひやごはん|きりみ|さしみ") != 0;
            if (!(senman || recipe)) return skip();
        }
    }

    // ---- 数詞の読みが語の一部でありうる場合
    {
        const SV nstr = s.substr(cd.begin, cd.numEnd - cd.begin);
        // …じゅう に じかん / …せん に ほん: 末尾の「に」が助詞かもしれない
        // たなかさん + …: 「さん」で始まる数詞は左が分からなければ数量の接尾が要る
        if (At(s, cd.begin, L"さん") && ls == 0 && rs < 3 &&
            !EndsAny(s, cd.begin, L"くるま|とらっく|じょうようしゃ|しゃりょう|ぎょうしゃ|かいしゃ|きぎょう|めーかー|じゅうたく|たてもの") &&
            !(c.kind == K_WARI && MatchAny(s, e, L"びき|まし") && EndsAny(s, cd.begin, L"ぜんぴん|ぜんしょうひん|ぜんてん|てんない|ぜんぶ|いまなら|さらに|ぜんしゅ")))  // ぜんぴんさんわりびき
            return reject();
        // 「…じゅう に ごうしつ」の「に」は助詞になれないので数詞の一部（さんびゃくにごうしつ）
        const bool noParticleCounter = (c.flags & F_NOWORD) && c.kind == K_GEN;
        if (!single && f == F_NI && ls == 0 && !noParticleCounter) return reject();
        if (!single && f == F_NI && v % 100 == 2 && v > 100 && !(L.pre && L.sure) && !noParticleCounter) return reject();
        // 「じっ」は 実際・実験・実行・実習 …
        if (nstr.size() >= 2 && nstr.substr(nstr.size() - 2) == L"じっ") {
            const wchar_t y0 = c.yomi[0];
            if (c.kind == K_SAI || c.kind == K_KEN || c.kind == K_KOU || c.kind == K_SHUU || c.kind == K_TEN || c.kind == K_TOU ||
                c.kind == K_SHA || c.kind == K_KYOKU || y0 == L'し' || y0 == L'せ' || y0 == L'そ' || y0 == L'つ' || y0 == L'ち')
                return reject();
        }
        // 「せん」1 語は 先・線・戦・選・専 … と紛れる。単位のはっきりした助数詞だけ
        if (single && f == F_SEN) {
            const bool unit = c.kanji[0] >= 0x30A0 && c.kanji[0] <= 0x30FF;
            if (!(unit || c.kind == K_EN || c.kind == K_NIN || c.kind == K_NEN || c.kind == K_HON || c.kind == K_MAI ||
                  c.kind == K_KO || c.kind == K_KAI || ((gNum129 & 16) && c.kind == K_JI && (L.qtyP || L.wo))))
                return reject();
        }
    }

    // ---- 助数詞ごとの判定
    const bool weakNum = single && (f == F_SAN || f == F_GO || f == F_YO || f == F_KU || f == F_SHI || f == F_KYUU ||
                                    f == F_SEN || f == F_JUU || f == F_JUT || f == F_NI);
    int lvl = c.lvl;
    if (!single) lvl -= (cd.np.morphs >= 3 ? 2 : 1);
    if (lvl < 0) lvl = 0;
    auto generic = [&](int level) {
        if (weakNum && ls == 0 && rs < 3) return false;
        return Lv(level, ls, rs);
    };

    switch (c.kind) {
        case K_JI: {
            if (v > 24) {  // 三十字以内
                if (!single && MatchAny(s, e, L"いない|いじょう|いか|ていど|づめ|くらい|ほど")) return accept(L"字");
                // v1.2.9 (num129 bit 16): あと千字書かないと (a count of characters left / to write)
                if ((gNum129 & 16) && (L.qtyP || L.wo) && rs >= 1 &&
                    MatchAny(s, e, L"かか|かい|かけ|かく|うた|うち|うっ|うつ|にまとめ|でまとめ|いない|いじょう|ていど|くらい|ぐらい|ほど|ずつ"))
                    return accept(L"字");
                return reject();
            }
            if (At(s, e, L"のぼ")) return reject();  // よじのぼる
            if (cd.niHead && L.timeP && !L.sure) {  // あさにじゅうじ
                // 夜を表す語のあとの「に＋二十時台」は二十時（こんやにじゅうじから = 今夜二十時から）
                if (!(v >= 20 && EndsAny(s, cd.begin, L"こんや|こんばん|よる|まいばん|やかん|しんや|さくや|ゆうべ|あすのよる|あしたのよる"))) return skip();
            }
            if (v == 0) return reject();
            if (f == F_NANA && ls < 3) return reject();
            const bool ra = MatchAny(s, e, L"はん|ごろ|すぎ|ちょうど|をすぎ|をまわ|しゅうごう|しゅっぱつ|かいし|いこう|まえ|から|まで|おき|はつ|ちゃく") != 0 ||
                            (At(s, e, L"だい") && (!single || L.timeP) && (MatchAny(s, e + 2, L"の|に|で|は|から|まで") || IsEnd(s, e + 2))) ||
                            (L.timeP && MinutesFollow(s, e)) ||  // ごごよじよんじゅっぷん
                            (At(s, e, L"で") && MatchAny(s, e + 1, L"しま|しめ|おわ|おしまい|しゅうりょう|へいてん|うちきり|きりあげ|あがり") &&
                             EndsAny(s, cd.begin, L"は|が|も"));  // まどぐちはさんじでしまる
            const bool rb = IsEnd(s, e) || MatchAny(s, e, L"に|です|でし|じゃ") != 0 ||
                            (At(s, e, L"だ") && (IsEnd(s, e + 1) || MatchAny(s, e + 1, L"よ|ね|け|か|っ|と"))) ||
                            (!single && MatchAny(s, e, L"ね|よ") && IsEnd(s, e + 1));  // じゅうにじね
            const bool rc = MatchAny(s, e, L"の|で|は|が|も|と|か|を|や|って|なら|より") != 0 && rs >= 1;
            if (!ra && !rb && !rc) return reject();
            if (At(s, e, L"に") && rs == 0) return reject();
            if (single && !ra && !(L.timeP && !EndsAny(s, cd.begin, L"まいにち|まいしゅう|まいとし|まいつき|まいにちに|まいしゅうに|まいとしに|まいつきに|いま|いまは|いまも"))) {  // にじがでる（虹）・くじをひく（籤）・さんじをまねく（惨事）
                const SV ns0 = s.substr(cd.begin, cd.numEnd - cd.begin);
                const bool weakJi = ns0 == L"に" || ns0 == L"く" || ns0 == L"さん" || ns0 == L"ご";
                if (weakJi && (At(s, e, L"を") || ((ns0 == L"に" || ns0 == L"く") && At(s, e, L"が")))) return reject();
            }
            if (L.timeP ||(L.num && (L.lastKind == K_NICHI || L.lastKind == K_GATSU))) return accept();
            if (L.num && L.lastKind == K_JI) return reject();
            if (EndsAt(s, cd.begin, L"もう") && L.qtyP && rb && !At(s, e, L"に")) return accept();  // もうさんじだ
            const bool hanLike = MatchAny(s, e, L"はん|ごろ|すぎ|ちょうど|をすぎ|をまわ") != 0;
            const size_t nlen = cd.numEnd - cd.begin;
            const SV ns = s.substr(cd.begin, nlen);
            if (!single || ns == L"しち") {  // じゅういちじ じゅうにじ しちじ …
                if (ra) return (ls >= 1 || hanLike) ? accept() : reject();
                if (rb) return ls >= 1 ? accept() : reject();
                return ls >= 2 ? accept() : reject();
            }
            if (ns == L"いち") {
                if (hanLike && ls >= 1) return accept();
                if (ra && ls >= 2 && MatchAny(s, e, L"から|まで|しゅうごう|しゅっぱつ|かいし")) return accept();
                return reject();
            }
            if (ns == L"く") {
                if (ra && ls >= 1 && !At(s, e, L"まえ") && !EndsAt(s, cd.begin, L"が")) return accept();
                // くじにおきる・くじにしゅっぱつ（籤に当たる とは右で分ける）
                if (At(s, e, L"に") && (ls >= 2 || L.timeP) &&
                    MatchAny(s, e + 1, L"おき|ねる|ねま|ねた|でる|でま|でか|しゅっぱつ|しゅうごう|あつま|かいし|はじま|おわ|かえ|まちあわせ|しゅっきん|しゅっしゃ"))
                    return accept();
                return reject();
            }
            if (ns == L"ろく" || ns == L"はち") {
                if (ra) return (ls >= 1 || hanLike) ? accept() : reject();
                if (rb) return ls >= 1 ? accept() : reject();
                return reject();
            }
            // v1.2.8 (num128 bit 16): 「…たら + 十時」で言い切る（めがさめたらじゅうじ = 目が覚めたら十時）
            if ((gNum128 & 16) && rb && !At(s, e, L"に") && EndsAny(s, cd.begin, L"たら|だら") &&
                (ns == L"じゅう" || ns == L"さん" || ns == L"よ" || ns == L"ご"))
                return accept();
            // に さん よ ご じゅう
            if (ra) return (ls >= 1 || (hanLike && !cd.singleNi && ns != L"ご")) ? accept() : reject();
            if (rb && ls >= 2 && At(s, e, L"に")) {
                if (ns == L"ご" && MatchAny(s, e, L"にきづ|にちゅうい|にきを|にかん|につい|にたい|にな|によ")) return reject();  // 誤字に気づく
                if (ns == L"に" && MatchAny(s, e, L"にかか|にいろ|にみと|にねが|にみえ")) return reject();  // 虹にかかる
                return accept();
            }
            if (ns == L"さん" && ls >= 2 && At(s, e, L"のおやつ")) return accept();
            return reject();
        }
        case K_JIKAN: {
            if (v > 999) return reject();
            if (f == F_NANA && single && ls == 0 && rs < 3) return reject();
            if (single && MatchAny(s, e, L"すう|せん")) return reject();  // 一次関数・二次感染
            if (cd.singleNi) {
                if (!(L.bos || L.num || L.wo || L.qtyP || L.freqP) && (IsBareParticle(s, e) || At(s, e, L"で"))) return reject();
                if (MatchAny(s, e, L"わり|たい|ない|がい|どおり|ぎれ|てき|きゅう|わく|さ|じく|すう|せん")) return reject();
                if (!L.sure && !L.freqDirect && !L.prob && rs < 3 &&
                    !(L.qtyP && rs >= 1 && !MatchAny(s, e, L"が|を|も")))
                    return reject();  // あさにじかん…（朝に時間）
                return accept();
            }
            if (weakNum && ls == 0 && rs < 3) return reject();
            if (single && f == F_KU && !(L.sure || L.pre)) return reject();
            if (single && f == F_GO && !(L.sure || rs >= 3)) return reject();
            return Lv(single ? 1 : 0, ls, rs) ? accept() : reject();
        }
        case K_FUN: {
            if (cd.singleNi) return (rs >= 1 || L.sure) ? accept() : reject();
            if (single && f == F_GO) return (Lv(2, ls, rs) && ls >= 1) ? accept() : reject();
            if (single && s[cd.numEnd] == L'ふ' && rs == 0 && ls < 2) return reject();
            if (single && (f == F_KYUU || f == F_YON || f == F_HAT)) return generic(2) ? accept() : reject();
            return generic(single ? 1 : 0) ? accept() : reject();
        }
        case K_NICHI: {
            if (v >= 2 && v <= 10) return reject();
            if (MatchAny(s, e, L"ようび|ようの|ようは|ように|ようも")) return reject();
            if (c.yomi[2] == L'か' && MatchAny(s, e, L"け|じ|が|こ")) return reject();  // にち+かんけい …
            if (v == 1) {
                if (L.dai || c.yomi[2] == L'か') return reject();
                D.noArabic = false;
                return accept();
            }
            if (v > 31 && single) return generic(2) ? accept() : reject();
            return accept();
        }
        case K_GATSU: {
            if (v < 1 || v > 12) return reject();
            if (cd.singleNi && !L.sure && !L.prob && !L.pre && rs == 0) return reject();
            {
                // 「…が つとめ／ついて／つづく」を月と取らない
                const bool monthR = IsEnd(s, e) || MatchAny(s, e, L"に|の|は|から|まで|も|が|を|や|で|だ|ごろ|ちゅう|まつ|じょうじゅん|"
                                                                  L"ちゅうじゅん|げじゅん|はじめ|なかば|いこう|いらい|いっぱい|ぶん|ど|ごう|"
                                                                  L"うまれ|づけ|ついたち|ふつか|みっか|よっか|いつか|むいか|なのか|ようか|"
                                                                  L"ここのか|とおか|はつか|じゅう|にじゅう|さんじゅう") != 0 ||
                                    (At(s, e, L"と") && !MatchAny(s, e + 1, L"め|っ|り|る|れ"));
                if (!monthR) return reject();
                if (MatchAny(s, e, L"がん|がっ|のう|のん|はん|はっ|もん|もっ|でん|にん|どう|やっ|やる")) return reject();
                if (single && (f == F_SHI || f == F_KU || f == F_GO || f == F_SAN) && ls == 0) return reject();
                if (single && f == F_KU && EndsAt(s, cd.begin, L"が")) return reject();
                if (single && (f == F_KU || f == F_SHI)) {  // やくがつく・はなしがつづく
                    if (!(L.bos || L.sure || L.timeP || L.prob)) return reject();
                    if (MatchAny(s, e, L"が|を") && !(L.list && L.lastKind == K_GATSU)) return reject();  // さんがつとしがつが
                }
            }
            return accept();
        }
        case K_NEN: {
            if (v % 1000 == 0 && v < 10000 && c.yomi[2] == 0 && MatchAny(s, e, L"す|し|でき|さ")) return reject();  // 専念する
            if (single && f == F_SEN) {
                if (rs >= 3 && ls >= 1 && !At(s, e, L"だけ")) return accept();
                return reject();
            }
            if (single && (f == F_YO || f == F_GO || f == F_KYUU)) {
                if (rs >= 3 || (ls >= 2 && rs >= 2) || (L.pre && rs >= 1)) return accept();
                if (f == F_GO && ls >= 1 && rs >= 1 && MatchAny(s, e, L"を|が|で|も|は|に")) return accept();
                // v1.2.8 (num128 bit 16): 余念 は「余念がない・余念なく・余念のない」の形だけ（にんきはよねんで = 任期は四年で）
                if ((gNum128 & 16) && f == F_YO && ls >= 1 && rs >= 1 && !MatchAny(s, e, L"が|なく|のな")) return accept();
                return reject();
            }
            if (MatchAny(s, e, L"いちくみ|にくみ|さんくみ|よんくみ|ごくみ|ろっくみ|ろくくみ|ななくみ|はちくみ") && (ls >= 1)) return accept();
            if (single && f == F_ICHI) return ((rs >= 1 || ls >= 2) && !At(s, e, L"ほっき")) ? accept() : reject();
            if (rs == 0) {
                if (MatchAny(s, e, L"れ|が|ま|し|ど|き|り|ぱ|だ|じ|ち|ぶ|げ|か|こ|ぴ|ぽ|ね|の|せ|ざ|ず|ぞ|な")) return reject();
                if (ls >= 3 || (!single && ls >= 1)) return accept();
                return reject();
            }
            if (cd.singleNi) return accept();
            if (single) return generic(2) ? accept() : reject();
            return generic(1) ? accept() : reject();
        }
        case K_SAI: {
            const SV ns = s.substr(cd.begin, cd.numEnd - cd.begin);
            if (ns == L"じっ" || v > 130) return reject();  // 実際・満載
            if (rs == 0 && !(At(s, e, L"じ") && MatchAny(s, e + 1, L"けんしん|の|を|が|は|に|むけ|よう|くらす|から"))) return reject();
            const bool ageR = MatchAny(s, e, L"のむすめ|のむすこ|のこが|のこは|のこを|のこに|のこも|のこども|のおとこのこ|のおんなのこ|のたんじょうび|のとき|のころ|"
                                             L"のおい|のめい|のまご|のいぬ|のねこ|のだんせい|のじょせい|のおとうと|のいもうと|"
                                             L"のあに|のあね|のちち|のはは|のそふ|のそぼ|のしょうねん|のしょうじょ|のじょし|"
                                             L"になっ|になる|になり|になれ|から|まで|いじょう|いか|みまん|じ|はん|とし|ちが|うえ|"
                                             L"した|くらい|ぐらい|です|でし|だっ|のはる|のなつ|のあき|のふゆ|のおとこ|のおんな|"
                                             L"でなくな|でけっこん|でしゅっさん|でそつぎょう|でにゅうがく|でたいしょく|でいんたい") != 0 ||
                              IsEnd(s, e) ||
                              ((gNum129 & 16) && MatchAny(s, e, L"にたっ|をむかえ|をすぎ|をこえ|のたんじょう"));  // v1.2.9: 一歳に達する
            if (single) {
                if (ns == L"いっ" && !(L.qtyP || L.num) && (IsEnd(s, e) || !MatchAny(s, e, L"の|に|で|から|まで|いじょう|いか|みまん|じ|はん"))) return reject();
                if (ns == L"いっ" || ns == L"さん" || ns == L"きゅう" || cd.singleNi) {
                    if (!ageR || IsEnd(s, e) || MatchAny(s, e, L"です|でし|だっ|から|まで|いか|いじょう|くらい|ぐらい")) {
                        if (!(ageR && ls >= 3)) return reject();
                    }
                    return ls >= 1 || L.sure ? accept() : reject();
                }
                if (!ageR) return reject();
                return ls >= 1 ? accept() : reject();
            }
            return (ageR || rs >= 1) ? accept() : reject();
        }
        case K_NIN: {
            if (v < 3) return reject();
            if (rs == 0 && MatchAny(s, e, L"き|げ|ず|し|む|ち|て|じ|か|ぎ|ぷ|さ|そ|た|ぴ") && !At(s, e, L"かぞく")) return reject();
            if (single) {
                const SV ns = s.substr(cd.begin, cd.numEnd - cd.begin);
                if (ns == L"じゅう" || ns == L"せん" || ns == L"よ" || ns == L"ご" || ns == L"く") {
                    if (ns == L"ご" && ls >= 2 && MatchAny(s, e, L"でよやく|でい|でさんか|でたべ|でのみ|であそ|でわけ|でとま|ではい|でしゅっぱつ|でりょこう|でくら|ですん"))
                        return accept();
                    // v1.2.9 (num129 bit 16): 十人で予約 (住人 does not do things as a group)
                    if ((gNum129 & 16) && ns == L"じゅう" && ls >= 1 && !EndsAt(s, cd.begin, L"の") &&
                        MatchAny(s, e, L"でよやく|でいっ|でいく|でいき|でさんか|でたべ|でのみ|であそ|でわけ|でとま|でしゅっぱつ|でりょこう|でかこ|でまわ|ぶん|ずつ|まで|くらい|ぐらい|ほど|いじょう|いない"))
                        return accept();
                    if (ns == L"ご" && MatchAny(s, e, L"さ|し|す|た|で|を|が|の|は")) {
                        if (!(L.qtyP && MatchAny(s, e, L"で|が|の|は|を"))) return reject();
                    }
                    if (rs >= 3 && ls >= 1) return accept();
                    if (L.qtyP && rs >= 1) return accept();
                    if (ns == L"よ" && ls >= 1 && MatchAny(s, e, L"で|ぶん|ずつ|とも|ぐみ|かぞく|がけ")) return accept();
                    if (ns == L"ご" && ls >= 3 && rs >= 2) return accept();
                    return reject();
                }
                if ((f == F_ROKU || f == F_NANA || f == F_SHICHI || f == F_HACHI) && rs >= 1) return accept();
                return generic(2) ? accept() : reject();
            }
            return generic(1) ? accept() : reject();
        }
        case K_MEI: {
            if (rs == 0 && !MatchAny(s, e, L"さま")) return reject();
            if (single) {
                const bool cue = HasAny(s, L"よやく|さんか|ぼしゅう|ていいん|さいよう|ごうかく|にんずう|しゅっせき|けっせき|おうぼ|さま");
                if (f == F_KYUU || f == F_ICHI) return (cue && ls >= 1 && rs >= 1) ? accept() : reject();
                if (f == F_SEN) return reject();  // 鮮明
                if (MatchAny(s, e, L"さま")) return accept();
                if (cd.singleNi) return (cue || L.sure) && rs >= 1 ? accept() : reject();
                return (rs >= 1 && (ls >= 2 || rs >= 3 || (cue && ls >= 1))) ? accept() : reject();
            }
            return generic(1) ? accept() : reject();
        }
        case K_KAI: {
            if (c.yomi[0] == L'が') {  // さんがい
                if (rs == 0 && !MatchAny(s, e, kFloorR)) return reject();
                return ls >= 1 || rs >= 2 ? accept(L"階") : reject();
            }
            if (MatchAny(s, e, L"ぎ|しゃ|けい|だん|じょう|もの|とう|けつ|さつ|はつ|ぜん|せい|てん|ふく|やく|わ|ご|が")) {
                if (!MatchAny(s, e, L"がうけつけ|がかいぎしつ|がじむしょ|がうりば|がれすとらん")) {
                    if (!At(s, e, L"が")) return reject();
                }
            }
            // v1.2.8 (num128 bit 32): 回 + する (のっくをさんかいします)
            // (を・頻度・数量の前置きのあとか、二語以上の数詞だけ: これでさんかいします は 散会)
            const bool suru = (gNum128 & 32) && c.yomi[0] == L'か' && (L.wo || L.freqP || L.qtyP || !single) &&
                              MatchAny(s, e, L"します|しまし|した|して|する|しよう|しない|しても|しなきゃ|しなけ|すれ") != 0;
            if (rs == 0 && !MatchAny(s, e, kFloorR) && !MatchAny(s, e, kTimesR) && !suru &&
                !(L.freqP && L.sure && c.yomi[0] == L'か' && MatchAny(s, e, L"くすり|は|しょくじ|ごはん|でんわ|めーる|れんらく|あさ|よる")))  // まいにちにかいくすりをのむ
                return reject();
            const SV ns = s.substr(cd.begin, cd.numEnd - cd.begin);
            if (ns == L"じっ" && MatchAny(s, e, L"き|く|け|こ")) return reject();  // じっか|いきたい (実家行きたい)
            if (ns == L"はち" && cd.begin > 0 && SV(L"のはがもでにをと、へ").find(s[cd.begin - 1]) == SV::npos) return reject();  // くやくしょ|は|ちかい (区役所は近い)
            const bool strict = single && (ns == L"ご" || ns == L"きゅう" || ns == L"はっ" || ns == L"せん");
            const bool copulaR = MatchAny(s, e, L"です|でし|だっ|だよ|だね") != 0 || IsEnd(s, e) || (At(s, e, L"だ") && IsEnd(s, e + 1));
            const bool topic = EndsAny(s, cd.begin, kFloorTopic) != 0;
            bool floor = MatchAny(s, e, kFloorR) != 0 || (topic && (copulaR || rs >= 1));
            if (!floor && !strict && (HasAny(s, kBuilding, 0, cd.begin) || ((gNum128 & 16) && EndsAny(s, cd.begin, L"やさんの|やさんは"))) &&
                (copulaR || MatchAny(s, e, L"に|で|の|へ|まで|から")))
                floor = true;  // (v1.2.8: パン屋さんの二階です)
            // v1.2.9 (num129 bit 16): 一階の喫煙所・二階のペット用品売り場 (the noun after の names a place in a building)
            if ((gNum129 & 16) && !floor && c.yomi[0] == L'か' && At(s, e, L"の")) {
                for (size_t p = e + 2; p < s.size() && p <= e + 14 && IsHira(s[p - 1]); ++p) {
                    if (!(IsEnd(s, p) || (SV(L"をにではがへも").find(s[p]) != SV::npos && GetRight(s, p) >= 1))) continue;
                    if (EndsAny(s, p, L"うりば|きつえんじょ|きつえんしつ|ちゅうしゃじょう|かいぎしつ|しんさつしつ|ろびー|ふろあ|かうんたー|まどぐち|"
                                      L"こーなー|てんぽ|ぶーす|おてあらい|といれ|ゆーてぃりてぃ|ふーどこーと|せんようぐち|えれべーたーほーる"))
                        floor = true;
                    break;
                }
            }
            bool times = L.freqP || L.qtyP || MatchAny(s, e, strict ? kTimesRStrict : kTimesR) != 0 || (suru && !strict);
            // v1.2.8 (num128 bit 16): 二階以上の部屋
            if ((gNum128 & 16) && !floor && c.yomi[0] == L'か') {
                const size_t sk = MatchAny(s, e, L"いじょう|いか");
                if (sk && MatchAny(s, e + sk, kFloorR)) { floor = true; times = false; }
            }
            if (!times && !strict && (L.wo || (ls >= 1 && !L.timeP)) && MatchAny(s, e, kVerbQ) && !MatchAny(s, e, L"ある|あり|あっ|いる|いま|いた"))
                times = true;
            if (!times && !floor && L.wo && IsEnd(s, e) && !single) times = true;  // すくわっとをにじゅっかい
            if (v > 99 && !times) return reject();
            if (floor == times) return reject();
            if (cd.singleNi && !L.sure && !L.prob && !L.pre) return reject();
            if (weakNum && ls == 0 && rs < 3) return reject();
            if (strict && ls == 0) return reject();
            return accept(floor ? L"階" : L"回");
        }
        case K_KO: {
            // v1.2.8 (num128 bit 8): households in a report of a power cut / water cut / damage (約二万戸が停電した)
            if ((gNum128 & 8) && (L.qtyP || v >= 100) &&
                HasAny(s, L"ていでん|だんすい|しんすい|せたい|かおく|ぜんかい|はんかい|ぜんしょう|はんしょう|ひなんしじ|ひなんかんこく") &&
                (IsEnd(s, e) || MatchAny(s, e, L"が|に|の|で|を|は|も|、|いじょう|あまり|ちかく|ほど|ていど|くらい|ぐらい")) &&
                !MatchAny(s, e, L"のう|のん|にん|にち|でき|はん|もう|もっ"))
                return accept(L"戸");
            if (v >= 10000) return reject();  // 二万戸
            if (rs == 0) return reject();
            if (MatchAny(s, e, L"う|ん|の|と|も|か|に|は|が")) {
                if (!MatchAny(s, e, L"かっ|かう|かい|から|も|が|は|の|に|と")) return reject();
                if (At(s, e, L"の") && rs != 1) return reject();
            }
            if (cd.singleNi) {  // にこにこ にこやか
                if (MatchAny(s, e, L"にこ|やか|り")) return reject();
                const bool verb = MatchAny(s, e, L"くださ|おねが|かっ|かう|かい|たべ|ずつ|とも|ほど|くらい|いれ|つか|もら|ある|あり|のこ|いじょう|ぶん") != 0;
                if ((L.wo || L.qtyP || L.num) && (verb || rs >= 2)) return accept();
                if ((L.prob || L.bos) && verb) return accept();
                return reject();
            }
            if (At(s, e, L"のれい")) return reject();
            if (single && ls == 0) return reject();
            if (single) {
                const SV ns = s.substr(cd.begin, cd.numEnd - cd.begin);
                if (L.wo && rs >= 1 && (ns == L"なな" || ns == L"きゅう" || ns == L"はっ") &&
                    MatchAny(s, e, L"もら|かっ|かう|かい|たべ|くださ|おねが|いれ|つか|あげ|とっ|ひろ|のこ|ずつ|ほど|くらい"))
                    return accept();  // みかんをななこもらった
                if (ns == L"なな") return (Lv(3, ls, rs) && (L.wo || L.pre)) ? accept() : reject();
                if (ns == L"よん" && At(s, e, L"ま")) return reject();  // 四コマ
                if (ns == L"きゅう" || ns == L"せん" || ns == L"ご" || ns == L"はっ") return Lv(3, ls, rs) ? accept() : reject();
                if (ns == L"いっ" && MatchAny(s, e, L"だて|じん")) return reject();
                return generic(2) ? accept() : reject();
            }
            return generic(1) ? accept() : reject();
        }
        case K_MAI: {
            if (MatchAny(s, e, L"にち|しゅう|つき|とし|あさ|ばん|ど|じ|かい|ご|る|っ|り|ねん|げつ|びょう|すう")) return reject();
            if (cd.singleNi) return (L.sure || L.pplP || ((L.prob || L.pre) && rs >= 1)) ? accept() : reject();
            if (single && ls >= 2 && (f == F_ICHI || f == F_YON || f == F_ROKU || f == F_NANA || f == F_HACHI || f == F_JUU)) return accept();
            if (single && (f == F_SAN || f == F_GO || f == F_KYUU || f == F_SEN)) return (Lv(2, ls, rs) && ls >= 1) ? accept() : reject();
            return generic(single ? 2 : 1) ? accept() : reject();
        }
        case K_HON: {
            const wchar_t h = s[cd.numEnd];
            if (h == L'ほ') {
                if (MatchAny(s, e, L"と|き|や|ね|じ|に|ば|ぶ|ら|か|し|て|の|だ|こ|め|も|ご|さ|せ|そ|ま|み|む|り|れ|ろ|わ|け|ち|つ|ぎ|ど|ぐ|ず|げ|が")) {
                    const SV ns0 = s.substr(cd.begin, cd.numEnd - cd.begin);
                    const bool okR = MatchAny(s, e, L"かっ|かう|かい|もっ|もら|のん|のむ|のみ|とっ|とる|つか|めの|めに|めで|めを|めは|めが|とも|みつか") ||
                                     (L.wo && MatchAny(s, e, L"みた|みて|みる|みま|かし|かり|よん|よみ|よむ") && !MatchAny(s, e, L"みたいな|みたいに|みたいだ|みたいで")) ||
                                     (!cd.singleNi && ns0 != L"ご" && At(s, e, L"の") && !MatchAny(s, e, L"のすこし|のわずか|のちょっと|のいちぶ|のきもち|のり|のう|のん"));  // よんほんのあし
                    if (!okR) return reject();
                }
                const SV ns = s.substr(cd.begin, cd.numEnd - cd.begin);
                if (cd.singleNi) {  // 日本
                    if (L.wo && (IsEnd(s, e) || MatchAny(s, e, L"くださ|おねが|ちょうだい|のん|のむ|のみ|かっ|かう|かい|もっ|ずつ|とも|ほど|くらい|いれ|つか|たべ|とっ|ぬい|おっ|もら|"
                                                               L"みた|みて|みる|みま|かし|かり|よん|よみ|よむ"))) return accept();
                    if (EndsAny(s, cd.begin, L"もう|あと") && MatchAny(s, e, L"くださ|おねが|ちょうだい|のん|のむ|のみ|かっ|かう|もっ|ずつ|ほど|くらい|たべ|ほし")) return accept();
                    if (cd.begin > 1 && s[cd.begin - 1] == L'が' && MatchAny(s, e, L"みつか|あり|ある|あっ|はえ|ぬけ|おれ|たりな|のこっ")) return accept();  // むしばがにほんみつかった
                    return reject();
                }
                if (single && ns == L"ご") {
                    if ((L.wo || L.qtyP) && (rs >= 2 || MatchAny(s, e, L"くださ|おねが|かっ|かう|のん|もっ|いれ|かして|かしま|かりて|かりま"))) return accept();
                    return reject();
                }
                if (single) return (Lv(2, ls, rs) && ls >= 1 && rs >= 1) ? accept() : reject();
                return generic(1) ? accept() : reject();
            }
            if (single && f == F_ROT && At(s, e, L"ぎ")) return reject();  // 六本木
            if (single && f == F_SEN) return Lv(3, ls, rs) ? accept() : reject();
            if (single && f == F_IT) {  // 一本（一本勝ち・一本化も同じ字）
                D.noArabic = rs == 0;
                return (ls >= 1 || rs >= 1) ? accept() : reject();
            }
            return generic(single ? 1 : 0) ? accept() : reject();
        }
        case K_DAI: {
            if (rs == 0 && !MatchAny(s, e, L"ぶん|め")) return reject();
            const bool tens = v >= 10 && v <= 90 && v % 10 == 0;
            const bool machine = HasAny(s, L"くるま|ばす|とらっく|たくしー|じてんしゃ|ばいく|ぱそこん|すまほ|てれび|きかい|しゃりょう|"
                                           L"じどうしゃ|ぷりんたー|えあこん|せんぷうき|かめら|ぴあの|べっど|れいぞうこ|せんたくき|"
                                           L"ちゅうしゃ|きゅうきゅうしゃ|しょうぼうしゃ|ぱとかー|たんまつ|さーばー|もにたー|"
                                           L"つくえ|てーぶる|そうじき|でんわ|けいたい|げーむき|ろぼっと|だいしゃ|じはんき");
            if (tens) {
                const bool ageR = MatchAny(s, e, L"のとき|のころ|のこうはん|こうはん|ぜんはん|なかば|のうち|になっ|になる|になり|にはい|"
                                                 L"のだんせい|のじょせい|のひと|のわかもの|のかいしゃいん|のりようしゃ|のふうふ|むけ|"
                                                 L"のおとこ|のおんな|のしゃいん|のがくせい|のかた|のきゃく|のせだい|のわか|のじょし|のだんし") != 0;
                if (ageR && (ls >= 1 || !single)) return accept(L"代");
                if (machine) {
                    if (rs >= 1 && (L.wo || L.prob || L.qtyP || L.pre) && !At(s, e, L"の")) return accept(L"台");
                    return reject();
                }
                if (MatchAny(s, e, L"の|から|まで|で|は|が|と|だ|です|も|を") && rs >= 1 && (ls >= 1 || !single)) {
                    if (single && !MatchAny(s, e, L"の|から|まで")) return reject();
                    return accept(L"代");
                }
                return reject();
            }
            if (!machine) {
                if (!(L.wo && MatchAny(s, e, L"もっ|かっ|かう|ちゅうもん|おねが|くださ|よやく|てはい|ようい|よん|よぶ"))) return reject();
            }
            if (At(s, e, L"め")) return reject();
            if (cd.singleNi) return (L.sure || L.prob) ? accept() : reject();
            if (single && (f == F_ICHI || f == F_KYUU || f == F_GO)) return (ls >= 1 && rs >= 1) ? accept() : reject();
            return (ls >= 1 || rs >= 1) ? accept() : reject();
        }
        case K_TOU: {
            if (c.yomi[0] == L'む') {  // v1.2.8 (num128 bit 16): じゅうたくにむねがぜんしょう（住宅二棟が全焼）。胸 と紛れるので両側の手がかりが要る
                if (!EndsAny(s, cd.begin, L"じゅうたく|たてもの|かおく|そうこ|みんか|あぱーと|こうしゃ")) return reject();
                if (!MatchAny(s, e, L"がぜんしょう|がはんしょう|がやけ|がもえ|がとうかい|がぜんかい|がはんかい|をぜんしょう|をやい|がこわ|がたお")) return reject();
                return accept(L"棟");
            }
            if (rs == 0) return reject();
            if (MatchAny(s, e, L"う|ん|の|と|も")) return reject();
            const bool bld = EndsAny(s, cd.begin, L"じゅうたく|たてもの|びる|まんしょん|いえ|そうこ|あぱーと|こうしゃ|かおく|みんか|こうじょう|"
                                                  L"じゅうたくが|たてものが|そうこが|みんかが|かおくが|じゅうたくを|たてものを") != 0 ||
                             MatchAny(s, e, L"がぜんしょう|がはんしょう|がやけ|がもえ|がとうかい|がぜんかい|がはんかい|をぜんしょう|がこわ|がたお") != 0;
            const bool ani = EndsAny(s, cd.begin, L"うし|うま|ぞう|くま|しか|いのしし|ぶた|ひつじ|やぎ|らいおん|とら|きりん|いるか|くじら|ぱんだ|ごりら|らくだ|"
                                                  L"うしが|うまが|ぞうが|くまが|しかが|ぶたが|うしを|うまを|ぞうを|くまを|しかを|ぶたを|うしは|うまは") != 0 &&
                             Boundary(s, cd.begin - EndsAny(s, cd.begin, L"うし|うま|ぞう|くま|しか|いのしし|ぶた|ひつじ|やぎ|らいおん|とら|きりん|いるか|くじら|ぱんだ|ごりら|らくだ|"
                                                                          L"うしが|うまが|ぞうが|くまが|しかが|ぶたが|うしを|うまを|ぞうを|くまを|しかを|ぶたを|うしは|うまは"));
            // v1.2.8 (num128 bit 16): くじの二等（しょうてんがいのくじびきで、にとうがあたった）
            if ((gNum128 & 16) && !bld && !ani && v <= 9 && ls >= 1 &&
                HasAny(s, L"くじびき|たからくじ|くじで|くじに|くじが|くじを|くじの|ちゅうせん|ふくびき|けいひん|にゅうしょう") &&
                MatchAny(s, e, L"が|を|に|は|で|だ|です|、"))
                return accept(L"等");
            if (bld == ani) return reject();
            if (single && (f == F_SEN || f == F_KYUU || f == F_GO)) return reject();
            if (cd.singleNi && !L.sure && !L.prob && !L.pre) return reject();
            return accept(bld ? L"棟" : L"頭");
        }
        case K_WA: {
            if (rs == 0 && L.wo && MatchAny(s, e, L"かいはじめ|かいだし|かいつづけ|かっ|かう|かわ|かお|かいま|かいた|そだて|みつけ|みかけ")) rs = 1;  // にわとりをごわかいはじめ
            if (rs == 0 || At(s, e, L"り")) return reject();
            const bool story = HasAny(s, L"どらま|あにめ|まんが|しりーず|さいしゅうかい|ほうそう|はいしん|れんさい|えぴそーど|ばんぐみ|しーずん") ||
                               ((gNum128 & 16) && HasAny(s, L"ねたばれ|みてほしい|みおわ|みおえ|いっきみ"));
            const bool bird = HasAny(s, L"とり|すずめ|からす|はと|にわとり|うさぎ|つる|あひる|ぺんぎん|いんこ|つばめ|すわん|はくちょう|かも");
            if (story == bird) return reject();
            if (cd.singleNi) {  // 庭
                if (story && L.bos && MatchAny(s, e, L"から|まで|め|で|が|は|を")) return accept(L"話");
                return reject();
            }
            if (ls == 0) return reject();
            return accept(story ? L"話" : L"羽");
        }
        case K_HAI: {
            const wchar_t h = s[cd.numEnd];
            const bool drink = HasAny(s, kDrinkCue);
            if (rs == 0 && !MatchAny(s, e, L"め")) return reject();
            if (h == L'ば') return reject();  // さんばい は「倍」の側で扱う
            if (single && f == F_IT) {
                const bool lcue = EndsAny(s, cd.begin, L"さいしょの|あさの|もう|あと|しめの|おおさじ|こさじ|こっぷ|ぐらす|ちゃわん|じょっき|かっぷ|とりあえず|まず|ゆうしょくごの|しごとのあとの|ふろあがりの") != 0;
                if (!lcue) return reject();
                if (EndsAny(s, cd.begin, L"もう|あと") && !MatchAny(s, e, L"くださ|おねが|のみ|のも|のん|どう|いかが|だけ|ずつ|おかわり|もら|いただ|たべ|ちょうだい|ほし|いこ|いく|のむ")) return reject();
                return accept();
            }
            if (cd.singleNi) {
                if (L.wo && drink && (IsEnd(s, e) || MatchAny(s, e, L"のん|のむ|のみ|たべ|おかわり|くださ|おねが|ずつ|も|ちゅうもん|たのん|たのむ"))) return accept();
                return reject();
            }
            if (!drink) return reject();
            if (single && f == F_GO) return (L.wo && rs >= 1) ? accept() : reject();
            return (ls >= 1 && rs >= 1) ? accept() : reject();
        }
        case K_BAI: {
            if (rs == 0 || (MatchAny(s, e, L"と|く|ば|お|き|て|し") && !((gNum128 & 16) && At(s, e, L"くらい")))) return reject();  // (v1.2.8: さんばいくらい)
            if (single && f == F_SAN && (HasAny(s, kDrinkCue) || ((gNum128 & 16) && HasAny(s, L"のめ|ぽっと|きゅうす")))) {
                if ((HasAny(s, L"おかわり|のん|のむ|のみ|たべ") || ((gNum128 & 16) && HasAny(s, L"のめ|のも"))) && ls >= 1) return accept(L"杯");
                return reject();
            }
            if (single && f == F_SEN) return reject();
            if (cd.singleNi) return (L.sure || L.prob || L.pre) && !At(s, e, L"ば") ? accept() : reject();
            if (single && (f == F_ICHI || f == F_KYUU)) return Lv(3, ls, rs) ? accept() : reject();
            return generic(single ? 2 : 1) ? accept() : reject();
        }
        case K_KEN: {
            if (rs == 0 && !MatchAny(s, e, L"ほうこく|れんらく|そうだん|め|ほうもん|まわ|たずね|かいけつ|せいやく|じゅちゅう|かくとく")) return reject();
            if (MatchAny(s, e, L"と|さ|し|か|こ|せ|ち|り|ぶ|ど|が|の|ぎ|げ")) {
                if (!MatchAny(s, e, L"から|が|の")) return reject();
            }
            const SV ns = s.substr(cd.begin, cd.numEnd - cd.begin);
            if (single && (ns == L"はっ" || ns == L"きゅう" || ns == L"ご" || ns == L"せん" || ns == L"じっ")) return reject();
            const bool caseL = HasAny(s, L"もんだい|しつもん|といあわせ|ちゅうもん|よやく|おうぼ|もうしこみ|くれーむ|じこ|じけん|ほうこく|"
                                         L"れんらく|いらい|そうだん|けいやく|みす|ふぐあい|ばぐ|あんけん|ほうもん|きゃくさき|めーる|"
                                         L"でんわ|とうこう|こめんと|ひがい|つうほう|しょうだん|めんせつ|じゅちゅう|ちゃくしん|ふりこみ|"
                                         L"とりひき|しょり|さぎ|とうなん|かさい|かじ|そうだん|もうしで|しんせい|へんぴん|きゃんせる") ||
                               ((gNum128 & 16) && HasAny(s, L"しょうにん|せいさん|けっさい|りんぎ|たすく|ちけっと|みたいおう|くじょう"));
            // (v1.2.8 num128 bit 16: のみ only as 飲み屋 / 飲みに …, not 精算の|未承認)
            const bool houseL = (gNum128 & 16)
                ? HasAny(s, L"いえ|みせ|いざかや|らーめんや|みんか|じゅうたく|はしご|となり|のみや|のみに|のみかい|のみある|かふぇ|ばー|やたい|きっさ|ほんや|とこや")
                : HasAny(s, L"いえ|みせ|いざかや|らーめんや|みんか|じゅうたく|はしご|となり|のみ|かふぇ|ばー|やたい|きっさ|ほんや|とこや");
            const bool caseR = MatchAny(s, e, L"ほうこく|れんらく|そうだん|あります|ありました|ある|みつか|はっせい|とど|うけ|しょり|たいおう|かくにん|おねが|ずつ") != 0;
            const bool houseR = MatchAny(s, e, L"め|いく|いこ|いき|いっ|よる|よっ|はしご|となり|さき|おいて|たて|もっ") != 0;
            bool isCase = caseL || caseR;
            const bool isHouse = houseL || houseR || (EndsAny(s, cd.begin, L"もう") && MatchAny(s, e, L"い|よ"));
            // v1.2.9 (num129 bit 16): あと一件で終わります (a count left: 件 unless a shop / house is in the sentence)
            if ((gNum129 & 16) && !isCase && !isHouse && EndsAny(s, cd.begin, L"あと|のこり|さらに|もう") && rs >= 1) isCase = true;
            if (isCase == isHouse) return reject();
            if (cd.singleNi && !L.sure) return reject();
            // v1.2.8 (num128 bit 16): a count of cases closing the sentence / list item (うち苦情一件。)
            const bool endCase = (gNum128 & 16) && isCase && IsEnd(s, e);
            if (single && ns == L"いっ" && !(L.qtyP || L.wo || caseR || houseR || (ls >= 1 && rs >= 2) || EndsAny(s, cd.begin, L"うち") || endCase)) return reject();
            if (ls == 0 && !EndsAny(s, cd.begin, L"うち") && !endCase) return reject();
            return accept(isCase ? L"件" : L"軒");
        }
        case K_SHA: {
            if (rs == 0 && !((gNum128 & 16) && MatchAny(s, e, L"くらべ|ひかく"))) return reject();  // さんしゃくらべたら
            const SV ns = s.substr(cd.begin, cd.numEnd - cd.begin);
            if (single && (ns == L"はっ" || ns == L"きゅう" || ns == L"ご" || cd.singleNi)) return reject();
            if (MatchAny(s, e, L"めんだん|かいだん|きょうぎ|たくいつ|かん|とも")) return reject();
            const bool cue = HasAny(s, L"ぎょうしゃ|かいしゃ|きぎょう|めーかー|とりひきさき|たしゃ|きょうごう|みつもり|ないてい|おうぼ|えんとりー|"
                                       L"せつめいかい|しゅうかつ|てんしょく|めんせつ|せんこう|しゅっぱん|しんぶん|ほけん|ぎんこう|だいりてん|こもん");
            if (!cue) return reject();
            if (single && ls == 0 && !EndsAny(s, cd.begin, L"ぎょうしゃ|かいしゃ|きぎょう|めーかー|たしゃ")) return reject();
            return accept();
        }
        case K_KOU: {
            if (rs == 0 || single == false) return reject();
            const SV ns = s.substr(cd.begin, cd.numEnd - cd.begin);
            if (ns == L"いっ" || ns == L"さん" || ns == L"きゅう" || ns == L"せん" || ns == L"はっ" || ns == L"ご" || cd.singleNi) return reject();
            if (!HasAny(s, L"じゅけん|がっこう|こうこう|ちゅうがく|だいがく|しぼうこう|へいがん|すべりどめ")) return reject();
            return (L.wo || L.qtyP) && rs >= 1 ? accept() : reject();
        }
        case K_TEN: {
            if (single && (At(s, e, L"さんてん") || (f == F_SAN && EndsAt(s, cd.begin, L"にてん")))) return reject();  // 二転三転
            if (rs == 0 && !MatchAny(s, e, L"さ|たか|ひく|とっ|とる|とれ|あり|ある|ござ")) return reject();
            if (MatchAny(s, e, L"き|い|か|け|こ|ぷ|ぽ|ぼ|じ|の|と")) {
                if (!MatchAny(s, e, L"いじょう|いか|いない|から|とっ|とる|とれ|の")) return reject();
                if (At(s, e, L"の") && rs != 1) return reject();
            }
            if (single) {
                const SV ns = s.substr(cd.begin, cd.numEnd - cd.begin);
                if (ns == L"はっ" || ns == L"きゅう" || ns == L"ご" || ns == L"せん" || ns == L"じゅう") return reject();
                const bool cue = MatchAny(s, e, L"あります|ありまし|ある|ござ|たか|ひく|とっ|とる|とれ|さ|いじょう|いか|いない|だけ|ほど|ぶん|ずつ") != 0;
                const bool test = HasAny(s, L"てすと|しけん|てんすう|へいきん|とくてん|さいてん|ぎだい|もんだい|ひょうか|せいせき|すこあ|しあい|ごーる");
                if (ns == L"いっ" || cd.singleNi) return (cue && (L.sure || L.prob || L.pre) && (ns != L"いっ" || ls >= 1)) ? accept() : reject();
                if (cue && ls >= 1) return accept();
                if (test && ls >= 1 && rs >= 1) return accept();
                return reject();
            }
            return generic(1) ? accept() : reject();
        }
        case K_EN: {
            if (rs == 0) {
                if (!MatchAny(s, e, L"やす|たか|ひく|あが|さが|はら|かか|ぶん|だま|さつ|いれ|おろ|かえ|かし|かり|もら|ため|ちょきん|しょうひ|ねあげ|ねさげ|ね|ぞう|げん|ぷらす|まいなす|"
                                    L"もんだい|ひつよう|たりな|たりる|こえ|ごえ|あつめ|つかっ|つかう|つかい|かせ|もうけ|ふりこ|うけと")) return reject();
                rs = 1;
            }
            if (v < 10) {
                if (MatchAny(s, e, L"だま")) return accept();
                if (f == F_GO || f == F_KYUU) return reject();
                return (ls >= 1 && rs >= 3) ? accept() : reject();
            }
            if (single && (f == F_JUU || f == F_SEN)) return (Lv(2, ls, rs) && (ls >= 1 || rs >= 3)) ? accept() : reject();
            return generic(single ? 1 : 1) ? accept() : reject();
        }
        case K_DO: {
            if (At(s, e, L"う") || At(s, e, L"ん")) return reject();
            const bool temp = HasAny(s, L"きおん|たいおん|おんど|ねつ|しつおん|すいおん|おーぶん|さいこう|さいてい|せっし|かくど|けいしゃ|ほくい|とうけい|なんい|かんき|もうしょ|ひょうてん");
            if (v == 1 || (v == 2 && single)) {
                // 一度・二度（回数）。温度としての算用数字表記はしない
                D.noArabic = true;
                if (rs == 0 && v == 2) return reject();
                const bool belowZero = EndsAny(s, cd.begin, L"れいか|ひょうてんか|まいなす") != 0;  // れいかにどまでさがった
                if (belowZero && MatchAny(s, e, L"まで|に|を|の|から|いか|ちか|くらい|ほど|あが|さが|だ|です|でし")) { D.noArabic = false; return accept(); }
                if (v == 2 && !MatchAny(s, e, L"と|め|も|ほど|くらい|ある|あり|あっ|です|だ|、|おこな|くりかえ|み|き|い|や") && !IsEnd(s, e) &&
                    !(temp && MatchAny(s, e, L"あが|さが|たか|ひく|じょうしょう|ていか")))
                    return reject();
                if (v == 2 && At(s, e, L"と") && MatchAny(s, e, L"とう|とり|とく|とこ|とど|とけ")) return reject();
                if (v == 1 && rs == 0 && ls == 0) return reject();
                if (v == 1 && MatchAny(s, e, L"く|け|り|ろ|ら|っ|きに")) return reject();
                if (v == 2 && temp && MatchAny(s, e, L"あが|さが|たか|ひく|じょうしょう|ていか")) D.noArabic = false;
                return accept();
            }
            if (single && v < 10) {
                D.noArabic = !temp;
                if (MatchAny(s, e, L"め|も|ほど|くらい|ぐらい|いじょう|いか") && ls >= 1) return accept();
                if (temp && rs >= 1 && ls >= 1) return accept();
                return reject();
            }
            if (rs == 0 && !MatchAny(s, e, L"だい") && !MatchAny(s, e, L"いちぶ|にぶ|さんぶ|よんぶ|ごぶ|ろくぶ|ななぶ|しちぶ|はちぶ|きゅうぶ")) {
                if (!(temp && ls >= 1)) return reject();
            }
            if (MatchAny(s, e, L"いちぶ|にぶ|さんぶ|よんぶ|ごぶ|ろくぶ|ななぶ|しちぶ|はちぶ|きゅうぶ") && !single) return accept();
            if (single && (f == F_JUU || f == F_SEN)) return (temp && ls >= 1) ? accept() : reject();
            if (v > 200 && !temp) return reject();
            if (ls == 0 && rs < 3 && !temp) return reject();
            return (ls >= 1 || rs >= 1) ? accept() : reject();
        }
        case K_BAN: {
            if (v == 1) return reject();  // 一番（辞書がそのまま出す）
            if (rs == 0) return reject();
            if (single && (f == F_GO || f == F_KYUU || f == F_JUU || f == F_SEN)) return reject();
            if (MatchAny(s, e, L"ご|ぐ|ど|と|か|の")) {
                if (!MatchAny(s, e, L"の") || rs != 1) return reject();
            }
            const bool cue = HasAny(s, L"のりば|ばんごう|ばす|ほーむ|でぐち|まどぐち|うけつけ|せいりけん|ばったー|れじ|ざせき|せき|じゅんばん|れーん|げーと|かうんたー|すくりーん");
            if (!cue) return reject();
            if (cd.singleNi && !L.sure && !L.prob) return reject();
            return (ls >= 1 && rs >= 1) ? accept() : reject();
        }
        case K_GOU: {
            if (rs == 0 && !MatchAny(s, e, L"たく|たい|ぶん")) return reject();
            if (MatchAny(s, e, L"か|け|と|り|い")) return reject();
            const bool rice = HasAny(s, L"こめ|ごはん|すいはん|さけ|にほんしゅ|しょうちゅう|とぎ|とい") || MatchAny(s, e, L"たく|たい");
            const bool gou = HasAny(s, L"たいふう|しんかんせん|のぞみ|ひかり|こだま|ざっし|こくどう|けんどう|はっこう");
            if (rice == gou) return reject();
            if (cd.singleNi && !L.sure) return reject();
            if (ls == 0 && !((gNum128 & 16) && gou && EndsAny(s, cd.begin, L"たいふう|こくどう|けんどう"))) return reject();  // 台風十号
            return accept(rice ? L"合" : L"号");
        }
        case K_I: {
            if (!HasAny(s, L"じゅんい|らんきんぐ|たいかい|れーす|しあい|せいせき|けっか|ゆうしょう|よせん|けっしょう|りーぐ|まらそん|こんくーる")) return reject();
            if (!MatchAny(s, e, L"になっ|になり|になる|にはい|にらんく|いない|いじょう|でし|です|だっ|にゅうしょう|つうか|のせいせき|に")) return reject();
            if (cd.singleNi && !L.sure) return reject();
            return ls >= 1 ? accept() : reject();
        }
        case K_KYOKU: {
            if (rs == 0 && !MatchAny(s, e, L"ひけ|ひい|ひく|うた|きい|きく|えんそう|ながし|おど|め")) return reject();
            if (!HasAny(s, L"ひけ|ひい|ひく|うた|きい|きく|えんそう|りくえすと|ながし|おど|ぴあの|ぎたー|からおけ|らいぶ|あるばむ|おんがく|ばんど|がっしょう|あんこーる")) return reject();
            if (cd.singleNi && !L.sure) return reject();
            if (single && (f == F_KYUU || f == F_GO || f == F_SAN) && ls < 2 &&
                !(ls >= 1 && MatchAny(s, e, L"ひい|ひけ|ひく|うたっ|うたう|うたい|えんそう|きいた|きいて")))  // ぴあのでさんきょくひいた
                return reject();
            return accept();
        }
        case K_SHUU: {
            const SV ns = s.substr(cd.begin, cd.numEnd - cd.begin);
            if (single && (ns == L"せん" || ns == L"きゅう" || ns == L"じっ" || ns == L"じゅっ")) return reject();
            if (cd.singleNi && !L.sure) return reject();
            if (!(L.wo || HasAny(s, L"こうてい|ぐらうんど|とらっく|こーす|まわり|みずうみ|いけ|こうえん|しま|せかい|がいしゅう", 0, cd.begin))) return reject();
            if (!(IsEnd(s, e) || MatchAny(s, e, L"はし|まわ|ある|した|して|する|しま|め|で|ほど|くらい|いじょう"))) return reject();
            return accept();
        }
        case K_JOU: {
            if (!single || v > 6) return reject();
            const bool drinkR = MatchAny(s, e, L"のむ|のん|のみま|のま|ずつのむ|ずつのん|ずつのみ|をのむ|をのん|をのみ|ふくよう|しょほう") != 0;
            const bool cue = HasAny(s, L"くすり|じょうざい|しょくご|しょくぜん|ふくよう|ねるまえ|しょほう|いたみどめ|さぷり|びたみん|あさばん|まいしょく");
            if (!drinkR && !(cue && (IsEnd(s, e) || MatchAny(s, e, L"ずつ|を|です|で")))) return reject();
            if (cd.singleNi && !L.sure) return reject();
            if ((f == F_SAN || f == F_GO || f == F_ROKU) && ls < 2 && !drinkR) return reject();
            return accept();
        }
        case K_LIMIT: {
            const SV ns = s.substr(cd.begin, cd.numEnd - cd.begin);
            if (!single || ns == L"さん" || ns == L"ご" || ns == L"きゅう" || ns == L"じゅう" || ns == L"せん" || v > 7) return reject();
            if (!(L.timeP || HasAny(s, L"じゅぎょう|きょうしつ|こうぎ|きゅうこう|じかんわり|ぜみ|たいいく|すうがく|えいご|こくご"))) return reject();
            if (!(IsEnd(s, e) || MatchAny(s, e, L"は|の|に|から|が|まで|で|と|も"))) return reject();
            if (cd.singleNi && !L.sure) return reject();
            return ls >= 1 ? accept() : reject();
        }
        case K_HAKU: {
            if (MatchAny(s, e, L"みっか|ふつか|よっか|いつか")) return accept();
            if ((gNum129 & 32) && MatchAny(s, e, L"にしょく|さんしょく|ふたしょく|しょくじつき|ちょうしょくつき|ゆうしょくつき")) return accept();  // v1.2.9: 一泊二食付き
            if (rs == 0 && !MatchAny(s, e, L"する|した|して|しま|でき")) return reject();
            if (!HasAny(s, L"りょこう|ほてる|やど|りょかん|とま|おんせん|きゃんぷ|しゅっちょう|しゅくはく|たいざい|よやく|つあー|みっか|ふつか") &&
                !(MatchAny(s, e, L"する|した|して|しま") && ls >= 1))
                return reject();
            if (cd.singleNi && !L.sure && !L.prob) return reject();
            if (single && f == F_IT && ls == 0) return reject();
            return accept();
        }
        case K_SHOKU: {
            if (!single || !(f == F_NI || f == F_SAN)) return reject();
            if (!(L.freqP || (MatchAny(s, e, L"ぶん|ぬき|つき") && ls >= 1))) return reject();
            if (cd.singleNi && !L.sure && !L.freqDirect) return reject();
            return accept();
        }
        case K_BU: {
            if (L.num && L.lastKind == K_DO) return reject();  // 度 + 分 は別扱い
            if (!HasAny(s, L"こぴー|いんさつ|しりょう|ぱんふれっと|かたろぐ|しょるい|けいやくしょ|ぷりんと")) return reject();
            if (!(IsEnd(s, e) || MatchAny(s, e, L"ずつ|くださ|おねが|ようい|いんさつ|こぴー|とっ|すっ|もっ|を|の|、"))) return reject();
            if (v == 1 && !MatchAny(s, e, L"ずつ|くださ|おねが|いんさつ|こぴー")) return reject();
            if (cd.singleNi && !L.sure) return reject();
            return (L.wo || L.qtyP || L.bos || L.prob) ? accept() : reject();
        }
        case K_HO: {
            if (f == F_MAN && !MatchAny(s, e, L"けい|う|ん")) return accept();
            // いっぽずつ・さんぽさがって・ひゃっぽゆずって（散歩・一方 とは右で分ける）
            if (v <= 100 && MatchAny(s, e, L"ずつ|すすむ|すすん|すすめ|さがっ|さがる|さがり|さがれ|ふみだ|ゆずっ|ゆずる|ゆずれ|ゆずり|てまえ|いない|いじょう") &&
                !(f == F_IT && At(s, e, L"てまえ")) && !(f == F_SAN && MatchAny(s, e, L"いない|いじょう|てまえ")))  // 散歩以上
                return accept();
            return reject();
        }
        case K_KUMI:
            return (L.num && L.lastKind == K_NEN && v <= 20) ? accept() : reject();
        case K_GYOU: {
            if (single && (f == F_SAN || f == F_KYUU || f == F_GO || f == F_SEN)) return reject();  // 産業・休業
            if (ls >= 1 && MatchAny(s, e, L"いない|いじょう|ていど|でまとめ|でかく|でせつめい|ずつ")) return accept();
            return reject();
        }
        case K_KAIKI: {
            if (!(IsEnd(s, e) || MatchAny(s, e, L"の|は|で|に|を|が|も|と|だ|です|ほうよう"))) return reject();
            if (cd.singleNi && !L.sure) return reject();
            return (ls >= 1) ? accept() : reject();
        }
        case K_WARI: {
            if (MatchAny(s, e, L"ぞう|げん|びき|まし|さくげん|あっぷ|だうん|おふ|たか|やす|ちか|ていど|いじょう|いか|ほど|くらい|ぐらい|よわ|きょう|じゃく")) rs = 3;
            if (rs == 0) return reject();
            if (cd.singleNi && !L.sure && !L.prob && !L.pre) return reject();
            if (single && ls == 0 && rs < 3) return reject();
            return generic(single ? 2 : 1) ? accept() : reject();
        }
        case K_HIN: {  // じゅっぷんでさんぴん（逸品・品質・さんぴん茶 は除く）
            if (f == F_IT || v > 100) return reject();
            if (MatchAny(s, e, L"ちゃ|しつ|しゅ|かく|せい|こう|じゃく|い|ぱ|もく|ばん")) return reject();
            if (rs == 0) return reject();
            if (!HasAny(s, L"れしぴ|りょうり|おかず|こんだて|つくる|つくれ|つくっ|ちゅうもん|ていしょく|ぜんさい|でざーと|めにゅー|"
                           L"しょうひん|しゅっぴん|ちょうり|じたん|おつまみ|べんとう|かんたん|ふくさい|しゅさい|おせち|もりあわせ"))
                return reject();
            if (cd.singleNi && !L.sure) return reject();
            return (ls >= 1 || rs >= 2) ? accept() : reject();
        }
        case K_RENBARE: {  // ガチャの じゅうれん（洗練・連絡・連休 … は右で分ける）
            if (single && (f == F_ICHI || f == F_SEN)) return reject();
            if (single && ls == 0) return reject();
            if (single && f == F_SAN && !(IsEnd(s, e) || MatchAny(s, e, L"で|め|ぶん|ずつ|ひい|ひく|がちゃ"))) return reject();  // やまださんれんの
            if (!(IsEnd(s, e) || MatchAny(s, e, L"での|でか|でで|で、|では|でも|で|の|が|を|は|も|め|ぶん|ずつ|だ|です|ひい|ひく|ひけ|ひこ|がちゃ|まわ")))
                return reject();
            if (MatchAny(s, e, L"でん|のう|もう|はん|だい|がく|めい")) return reject();
            if (!HasAny(s, L"がちゃ|かくてい|ひい|ひく|ひけ|ひこ|しょうかん|ぴっくあっぷ|せきせい|てんじょう|きゃら|ごうせい|すりーせぶん|ゆーえすあーる|えすえすあーる"))
                return reject();
            if (cd.singleNi && !L.sure) return reject();
            return accept();
        }
        case K_REN: {
            if (single && (f == F_ICHI || f == F_SEN)) return reject();
            if (cd.singleNi && !L.sure && !L.prob) return reject();
            if (weakNum && ls == 0 && rs < 3) return reject();
            return accept();
        }
        default:
            break;
    }
    // ---- 一般の助数詞
    if (SV(c.yomi) == L"げんめ" && HasAny(s, L"いざかや|のみや|はしご|ばー|やたい|みせ|らーめんや|すなっく")) {  // さんげんめのいざかや
        if (rs == 0) return reject();
        return accept(L"軒目");
    }
    if (c.yomi[0] == L'に' && c.yomi[2] == L'ま' && v == 1) D.noArabic = true;  // 一人前
    if (c.yomi[0] == L'ば' && c.yomi[1] == L'ん' && c.yomi[2] == L'せ' && At(s, e, L"じ")) return reject();  // 二番煎じ
    if ((gNum128 & 16) && c.yomi[0] == L'ば' && c.yomi[1] == L'ん' && c.yomi[2] == L'ち' && At(s, e, L"か")) return reject();  // v1.2.8: いちばんちかい（一番近い）
    if ((gNum128 & 16) && c.yomi[0] == L'か' && c.yomi[1] == L'し' && MatchAny(s, e, L"う|く|ぶ|ょ")) return reject();  // v1.2.8: 参加賞・過食
    if (c.flags & F_NOWORD) {
        if (weakNum && ls == 0 && rs < 3) return reject();
        if (single && c.lvl > 0 && !generic(c.lvl)) return reject();
        return accept();
    }
    if (c.yomi[0] == L'ひ' && c.yomi[1] == L'き' && cd.singleNi) {  // …に引き続き
        if (rs == 0 || MatchAny(s, e, L"つづ|つぎ|つけ|つい|こも|だし|だす|わけ|わた|とり|とる|とめ|とっ|かえ|おこ|あげ|あい|あわ|さが|さげ|ず|ぬ|のば|"
                                      L"はら|よせ|しめ|うけ|こし|こす|こむ|まわ|たて|たつ|のこ|おと|はな|かけ|あて|いれ|だ"))
            return reject();
    }
    if (c.yomi[0] == L'び' && single && (f == F_JUU || f == F_KYUU)) {  // 重病・急病
        return ((rs >= 3 && ls >= 1) || (L.qtyP && rs >= 1)) ? accept() : reject();
    }
    if (c.yomi[0] == L'せ' && c.yomi[1] == L'い' && single) {  // 世紀: 発声器官
        if (f == F_HAT || f == F_KYUU || f == F_GO || f == F_SEN || rs == 0 || ls == 0) return reject();
    }
    if (c.yomi[0] == L'ね' && c.yomi[2] == L'せ' && rs == 0) return reject();   // ねんせい + かつ…
    if (c.yomi[0] == L'ね' && c.yomi[2] == L'か' && rs == 0 && MatchAny(s, e, L"けい|じ|がえ|こう|こく|ぱい|りょう|せい|さつ|しゃ|そう|どう")) return reject();
    if (c.kind == K_FREQUNIT && c.yomi[0] == L'し' && single) {  // しゅうかん
        if (rs == 0 && MatchAny(s, e, L"し|て|が|づ|か")) return reject();
        if (cd.singleNi && !L.sure && !MatchAny(s, e, L"かか|まえ|ご|ほど|くらい|やす|たいざい|にゅういん") &&
            !(rs >= 2 && !L.timeP && (L.prob || L.wo || L.num || L.qtyP)))
            return reject();
    }
    if (c.yomi[0] == L'き' && c.yomi[1] == L'ろ' && c.yomi[2] == 0 && At(s, e, L"く") && !At(s, e, L"くらい")) return reject();  // 記録
    if (c.yomi[0] == L'ひ' && c.yomi[1] == L'き' && single && (f == F_SEN || f == F_MAN)) return reject();  // 線引き
    // v1.2.9 (num129 bit 32): an exchange rate (一ドル百五十円台)
    if ((gNum129 & 32) && rs == 0 && c.yomi[0] == L'ど' && c.yomi[1] == L'る') {
        std::vector<NumParse> t;
        ParseNumerals(s, e, t);
        for (const auto& p : t) if (At(s, p.end, L"えん")) { rs = 2; break; }
    }
    if (rs == 0 && c.lvl >= 2 && ls < 3) return reject();
    return generic(lvl) ? accept() : reject();
}

// ------------------------------------------------------------------ 和語の日付
struct WagoDay { const wchar_t* y; unsigned v; int risk; };  // risk: 0 安全 / 1 やや / 2 強い文脈が要る
inline const WagoDay kWago[] = {
    {L"にじゅうよっか", 24, 0}, {L"じゅうよっか", 14, 0}, {L"ついたち", 1, 0}, {L"ふつか", 2, 0}, {L"みっか", 3, 0},
    {L"よっか", 4, 1}, {L"いつか", 5, 2}, {L"むいか", 6, 1}, {L"なのか", 7, 2}, {L"ようか", 8, 2},
    {L"ここのか", 9, 0}, {L"とおか", 10, 2}, {L"はつか", 20, 1},
};

inline bool StartChar(wchar_t c) {
    switch (c) {
        case L'い': case L'に': case L'さ': case L'よ': case L'し': case L'ご': case L'ろ': case L'な': case L'は':
        case L'き': case L'く': case L'じ': case L'ひ': case L'せ': case L'つ': case L'ふ': case L'み': case L'む':
        case L'と': case L'こ':
            return true;
        default:
            return false;
    }
}

// ------------------------------------------------------------------ v1.2.9 (num129 bit 1): 曜日
struct WeekTok { const wchar_t* y; const wchar_t* k; bool amb; };
inline const WeekTok kWeek[] = {
    {L"げつよう", L"月曜", false}, {L"かよう", L"火曜", true}, {L"すいよう", L"水曜", false}, {L"もくよう", L"木曜", false},
    {L"きんよう", L"金曜", false}, {L"どよう", L"土曜", false}, {L"にちよう", L"日曜", false},
};
inline size_t WeekWordAt(SV s, size_t i) {
    for (const auto& w : kWeek) if (At(s, i, w.y)) return SV(w.y).size();
    return 0;
}
// prevEnd: the end of the weekday phrase before (or npos). かよう (通う・歌謡・かような) needs a cue of its own.
inline bool WeekdayAt(SV s, size_t i, size_t prevEnd, Phrase& out) {
    for (const auto& w : kWeek) {
        const SV y(w.y);
        if (!At(s, i, y)) continue;
        size_t e = i + y.size();
        const size_t gap = (prevEnd != static_cast<size_t>(-1) && i >= prevEnd) ? i - prevEnd : static_cast<size_t>(-1);
        const bool listL = gap == 0 || (gap <= 2 && MatchAny(s, prevEnd, L"か|と|や|から|、|・|〜|まで") == gap);
        const bool weekN = EndsAny(s, i, L"らいしゅうの|こんしゅうの|せんしゅうの|さらいしゅうの|まいしゅうの|つぎの|こんどの|"
                                         L"らいしゅうは|こんしゅうは|せんしゅうは|まいしゅうは|かくしゅう") != 0;
        const bool weekA = EndsAny(s, i, L"らいしゅう|こんしゅう|せんしゅう|さらいしゅう|まいしゅう") != 0;
        if (!(Boundary(s, i) || weekN || weekA || listL)) return false;
        bool bi = false;
        if (At(s, e, L"び") && !(e + 1 < s.size() && IsSmallOrLong(s[e + 1]))) { bi = true; e += 1; }
        if (e < s.size() && IsSmallOrLong(s[e])) return false;
        if (!bi && !IsEnd(s, e) &&
            !MatchAny(s, e, L"は|に|の|か|と|も|や|まで|から|です|でし|だ|なら|じゃ|、|ごご|ごぜん|あさ|よる|ひる|ゆうがた|いがい|いこう|ずつ|ごと|でも|で"))
            return false;
        if (w.y[0] == L'ど' && MatchAny(s, e, L"のうし|のひ|うし|ぼし")) return false;  // 土用の丑・土用干し
        if (w.amb && !bi) {
            const size_t m = MatchAny(s, e, L"か|と|や|から|、|・|まで");
            const bool listR = m && WeekWordAt(s, e + m) != 0;
            const bool timeR = MatchAny(s, e, L"ごご|ごぜん|のごご|のごぜん|のあさ|のよる|のひる|のゆうがた|にかいさい|にかいせつ") != 0;
            // (まいしゅうかようから・らいしゅうかようなら・…かよう。 are 通う as often: only what 通う cannot take)
            const bool weakR = MatchAny(s, e, L"は|に|も|です|でし|だ|じゃ") != 0;
            if (!(listL || listR || timeR || weekN || (weekA && weakR))) return false;
            if (MatchAny(s, e, L"の") && !(listL || listR || timeR || weekN)) return false;
        }
        out = Phrase{i, e, std::wstring(w.k) + (bi ? L"日" : L""), std::wstring()};
        return true;
    }
    return false;
}

}  // namespace detail

// sentenceReading: 文全体の読み（ひらがな + 長音 + 記号）。句どうしは重ならず、begin の昇順で返す。
inline std::vector<Phrase> FindNumberPhrases(std::wstring_view sentenceReading) {
    using namespace detail;
    const SV s = sentenceReading;
    std::vector<Phrase> out;
    std::vector<NumParse> nums;
    size_t lastEnd = static_cast<size_t>(-1);
    int lastKind = -1;
    const size_t n = s.size();
    size_t i = 0;
    size_t tailBlock = 0;  // 退けた数詞の途中からは始めない（さんじゅうにん → じゅうにん）
    size_t weekEnd = static_cast<size_t>(-1);  // v1.2.9: the end of the last weekday phrase (かようかすいよう)
    while (i < n) {
        // ---- v1.2.9 (num129 bit 1): 曜日
        if ((gNum129 & 1) && (out.empty() || out.back().end <= i)) {
            Phrase wp{};
            if (WeekdayAt(s, i, weekEnd, wp)) {
                out.push_back(wp);
                weekEnd = wp.end; lastEnd = static_cast<size_t>(-1); lastKind = -1; i = wp.end;
                continue;
            }
        }
        // ---- v1.2.9 (num129 bit 8): いっぱい = 一杯 (a drink, a measure) or いっぱい (full, a lot)
        if ((gNum129 & 8) && At(s, i, L"いっぱい") && !EndsAny(s, i, L"せい|め|いっぱい") && !At(s, i + 4, L"いっぱい") &&
            !(i + 4 < n && IsSmallOrLong(s[i + 4]))) {
            const size_t e = i + 4;
            const bool fullR = MatchAny(s, e, L"になっ|になり|になる|になれ|になら|だっ|です|でし|なので|なの|なん") != 0 ||
                               (At(s, e, L"だ") && (IsEnd(s, e + 1) || MatchAny(s, e + 1, L"よ|ね|な|し|か|け|から")));
            // (ください・ちょうだい only with a drink in the sentence: あめをいっぱいください is a lot of candy)
            const bool drinkR = (MatchAny(s, e, L"のもう|のまない|のみにいか|のみにいこ|のみませ|のみたい|やろう|やらない|やりませ|ひっかけ|おご|"
                                                L"おかわり|だけのみ|だけのも|いかが") != 0 ||
                                 (MatchAny(s, e, L"くださ|ちょうだい") && HasAny(s, kDrinkCue)) ||
                                 (At(s, e, L"どう") && (IsEnd(s, e + 2) || MatchAny(s, e + 2, L"です|か|よ|ぞ")))) &&
                                !At(s, e, L"のみず");
            const bool measureL = EndsAny(s, i, L"こっぷ|かっぷ|ぐらす|ちゃわん|じょっき|おおさじ|こさじ|すぷーん|おたま|おわん|どんぶり|れんげ") != 0 &&
                                  (IsEnd(s, e) || MatchAny(s, e, L"の|ぶん|ずつ|を|が|くらい|ほど|と|、")) && !fullR;
            const bool drinkL = EndsAny(s, i, L"さいしょの|あさの|しめの|ねるまえの|ふろあがりの|しごとあとの|しごとおわりの|しごとがえりの|"
                                              L"しごとおわりに|しごとがえりに|かえりに|ゆうしょくごの") != 0 &&
                                !fullR && !MatchAny(s, e, L"に|で|な|あ|い|つ");
            const bool drinkN = At(s, e, L"の") &&
                                MatchAny(s, e + 1, L"こーひー|おちゃ|びーる|さけ|わいん|こうちゃ|ぎゅうにゅう|すーぷ|みそしる|らーめん|ごはん|おゆ|じゅーす|にほんしゅ|かくてる") != 0;
            const bool kanji = drinkR || measureL || drinkL || drinkN;
            out.push_back(Phrase{i, e, kanji ? L"一杯" : L"いっぱい", kanji ? L"1杯" : L""});
            lastEnd = static_cast<size_t>(-1); lastKind = -1; i = e;
            continue;
        }
        if (!StartChar(s[i])) { ++i; continue; }
        if (At(s, i, L"ごご") && Boundary(s, i) && !MatchAny(s, i, L"ごごうしゃ|ごごうしつ|ごごうせん|ごごうき")) { i += 2; continue; }  // 午後（ごごうしゃ = 五号車）
        const Left L = GetLeft(s, i, lastEnd, lastKind);
        if (i < tailBlock && !L.pre) { ++i; continue; }

        // ---- v1.2.8 (num128 bit 2): ひと / ふた + a unit noun the model reads as 人 / 蓋 + noun (ひとえき = 一駅, ふたけた = 二桁)
        if ((gNum128 & 2) && (At(s, i, L"ひと") || At(s, i, L"ふた")) &&
            (Boundary(s, i) || EndsAny(s, i, L"もう|あと|たった|わずか|ほんの|さらに|ただ|まだ|やく"))) {
            struct WagoUnit { const wchar_t* y; const wchar_t* k; bool futa; };
            static const WagoUnit kUnit[] = {
                {L"えき", L"駅", true}, {L"けた", L"桁", true}, {L"さら", L"皿", true}, {L"たば", L"束", true},
                {L"びん", L"瓶", true}, {L"ふさ", L"房", true}, {L"はり", L"針", true}, {L"さじ", L"さじ", true},
                {L"つき", L"月", false}, {L"かけら", L"かけら", false},
            };
            const bool hito = s[i] == L'ひ';
            bool done = false;
            for (const auto& u : kUnit) {
                if (!hito && !u.futa) continue;
                const SV y(u.y);
                if (!At(s, i + 2, y)) continue;
                const size_t e = i + 2 + y.size();
                if (e < n && IsSmallOrLong(s[e])) break;
                const bool r = IsEnd(s, e) ||
                               MatchAny(s, e, L"を|の|で|が|は|も|に|と|ずつ|だけ|ほど|くらい|ぐらい|ぶん|あたり|まえ|さき|てまえ|ごと|おき|ぶり|かん|"
                                              L"だ|です|でし|かっ|かう|かい|もど|のりすご|のりこ|まちが|ちが|あるい|あるく|たべ|のん|のみ|のむ|"
                                              L"いれ|たっ|たつ|すぎ|もら|あけ|ぬい|ぬっ|ぬう|へっ|ふえ|たりな|しか|いじょう|いない|いか") != 0;
                if (!r || MatchAny(s, e, L"いる|いた|いま|かいし|かいぎ|かいて|かいた|かいま")) break;  // ひとさらい・ひとつきいた
                std::wstring k;
                if (SV(u.k) == SV(u.y)) k = std::wstring(hito ? L"ひと" : L"ふた") + u.k;      // ひとかけら
                else if (u.y[0] == L'つ' && u.y[1] == L'き') k = std::wstring(L"ひと") + u.k;  // ひと月（一月 は いちがつ）
                else k = std::wstring(hito ? L"一" : L"二") + u.k;
                out.push_back(Phrase{i, e, k, std::wstring()});
                lastEnd = static_cast<size_t>(-1); lastKind = -1; i = e; done = true;
                break;
            }
            if (done) continue;
        }

        // ---- 和語の日付（ふつか みっか … はつか）
        {
            bool done = false;
            for (const auto& w : kWago) {
                const SV y(w.y);
                if (!At(s, i, y)) continue;
                size_t e = i + y.size();
                if (e < n && IsSmallOrLong(s[e])) continue;
                std::wstring k = ToKanji(w.v, false) + L"日", a = std::to_wstring(w.v) + L"日";
                // 間・目
                bool ext = false;
                if (At(s, e, L"かん") && !MatchAny(s, e + 2, L"け|じ|が|こ|り|ど|さ|し|た|ち|て|と|ぱ|ぺ|き|ご|げ|ぜ|ば|べ|ぼ|ゆ|よ|わ|ん")) {
                    k += L"間"; a += L"間"; e += 2; ext = true;
                } else if (At(s, e, L"め") && (IsEnd(s, e + 1) || MatchAny(s, e + 1, L"の|に|で|は|が|を|も|と|か|から|まで|だ|です|くらい"))) {
                    k += L"目"; a += L"目"; e += 1; ext = true;
                }
                const int rs = GetRight(s, e);
                const bool strongL = L.num || L.timeP || L.qtyP || L.freqP;
                const bool dateL = (L.lastKind == K_GATSU && (L.num || (L.pre && L.timeP && lastEnd + 1 == i))) ||
                                   EndsAny(s, i, L"あと|まいつき|まいげつ|こんげつ|らいげつ|せんげつ|よくげつ|こんげつの|らいげつの|"
                                                 L"せんげつの|よくげつの|まいつきの|まいげつの") != 0;
                const bool iBlock = At(s, e, L"い") && !MatchAny(s, e, L"いない|いじょう|いこう");  // みっかい（密会）
                bool ok = false;
                if (w.v == 24 && !(L.sure || L.prob || L.pre)) ok = false;
                else if (iBlock) ok = false;
                else if (w.risk == 0) {
                    ok = !((w.v == 3 || w.v == 2) && rs == 0 && L.ls == 0 && !ext && !At(s, e, L"よい") && !At(s, e, L"ぼうず"));
                    // v1.2.9 (num129 bit 2): ここの|カフェ・ここの|会社 (ここのか starts with the common ここの)
                    if ((gNum129 & 2) && w.v == 9 && !ext && rs == 0 && !dateL && !L.num) ok = false;
                }
                else if (w.v == 20) {  // …は つかう／つかまえる／つかめる
                    ok = (dateL || L.bos) && rs >= 1 && !MatchAny(s, e, L"まえ|め|ま|み|も|わ|え|お|う|っ|れ|ん");
                    if (ext && (dateL || L.bos) && At(s, e - 2, L"かん")) ok = true;
                }
                else if (w.risk == 1) ok = ext ? (L.ls >= 1 || rs >= 1) : ((strongL && rs >= 1) || (L.ls >= 1 && rs >= 2) || (L.ls >= 2 && rs >= 1));
                else {
                    const bool rStrong = MatchAny(s, e, L"いない|いじょう|ぶん|まえ|まで|ほど|くらい|ぐらい") != 0 || ext;
                    if (dateL && (rs >= 1 || IsEnd(s, e))) ok = true;
                    else if (rStrong && w.v == 7) ok = EndsAt(s, i, L"ご") && At(s, e, L"いない");
                    else if (rStrong && (L.ls >= 1 || EndsAt(s, i, L"ご"))) ok = !(At(s, e, L"まえ") || At(s, e, L"まで")) || L.ls >= 2;
                    // v1.2.7 (num127): いつかほど / いつかくらい is a duration too (修理にいつかほどかかります)
                    if (w.v == 5 && ok && !dateL && !ext &&
                        !MatchAny(s, e, gNum127 ? L"いない|いじょう|ぶん|ほど|くらい|ぐらい" : L"いない|いじょう|ぶん")) ok = false;
                    if (w.v == 5 && ok && dateL && !L.num && !(IsEnd(s, e) || MatchAny(s, e, L"まで|に|から|の|は|が|です|だ|かん|ごろ|いない|いじょう|ぶん"))) ok = false;
                    if (ok && rs == 0 && !ext) ok = false;
                    // v1.2.9 (num129 bit 4): 平年より|五日|早い, 初出勤は|五日|からです, 五日|前に届いた
                    // (いつか = someday does not take より…早い, から です, or 前に + a past event)
                    if ((gNum129 & 4) && w.v == 5 && !ok && !ext) {
                        if (EndsAt(s, i, L"より") && MatchAny(s, e, L"はやい|はやく|はやま|はやめ|おそい|おそく|おくれ|のび|まえ")) ok = true;
                        else if (i > 0 && SV(L"はがも").find(s[i - 1]) != SV::npos && MatchAny(s, e, L"から|まで") == 2 &&
                                 (IsEnd(s, e + 2) || MatchAny(s, e + 2, L"です|でし|だ|の|に|で|は|、|ね|よ|って|じゃ|かな|ですか")))
                            ok = true;
                        else if (L.ls >= 1 && At(s, e, L"まえ") && MatchAny(s, e + 2, L"に|の|から|まで|です|でし|、") &&
                                 !MatchAny(s, e + 2, L"にすす|にで|にふみ|にむか|にすすめ|のよう|のめり|にもど|をむ"))
                            ok = true;
                    }
                }
                if (ok) {
                    if (At(s, e, L"よい") || At(s, e, L"ぼうず")) a.clear();  // 二日酔い・三日坊主
                    out.push_back(Phrase{i, e, k, a});
                    lastEnd = e; lastKind = K_NICHI; i = e; done = true;
                }
                break;
            }
            if (done) continue;
        }

        ParseNumerals(s, i, nums);
        if (nums.empty()) { ++i; continue; }

        // ---- 大さじ二 / 震度五強
        if (EndsAny(s, i, L"おおさじ|こさじ")) {
            const NumParse* b = nullptr;
            for (const auto& p : nums) {
                if (p.morphs != 1 || IsFinalOnly(p.last) || p.value > 9) continue;
                const size_t e = p.end;
                const bool r = IsEnd(s, e) || At(s, e, L"を") || At(s, e, L"ずつ") ||
                               (At(s, e, L"と") && !MatchAny(s, e + 1, L"る|っ|り|れ|ろ|ら"));
                if (r && (!b || p.end > b->end)) b = &p;
            }
            if (b) {
                out.push_back(Phrase{i, b->end, ToKanji(b->value, false), ToArabic(b->value)});
                lastEnd = static_cast<size_t>(-1); lastKind = -1; i = b->end;
                continue;
            }
        }
        if (EndsAny(s, i, L"しんど")) {
            const NumParse* b = nullptr;
            for (const auto& p : nums) {
                if (p.morphs != 1 || IsFinalOnly(p.last) || p.value > 7) continue;
                b = &p;
                break;
            }
            if (b) {
                size_t e = b->end;
                std::wstring k = ToKanji(b->value, false), a = ToArabic(b->value);
                if (At(s, e, L"きょう")) { k += L"強"; a += L"強"; e += 3; }
                else if (At(s, e, L"じゃく")) { k += L"弱"; a += L"弱"; e += 3; }
                if (IsEnd(s, e) || MatchAny(s, e, L"の|を|で|が|いじょう|ていど|くらい|と|から|まで|だ")) {
                    // v1.2.8 (num128 bit 16): the phrase holds 震度 too (しん|ど|よん would stay 新土)
                    if ((gNum128 & 16) && i >= 3 && (out.empty() || out.back().end <= i - 3))
                        out.push_back(Phrase{i - 3, e, L"震度" + k, a.empty() ? a : L"震度" + a});
                    else
                    out.push_back(Phrase{i, e, k, a});
                    lastEnd = static_cast<size_t>(-1); lastKind = -1; i = e;
                    continue;
                }
            }
        }

        // ---- 要介護二 / 要支援一（数詞だけを返す）
        if (EndsAny(s, i, L"ようかいご|ようしえん")) {
            const NumParse* b = nullptr;
            const unsigned maxV = EndsAt(s, i, L"ようしえん") ? 2u : 5u;
            for (const auto& p : nums) {
                if (p.morphs != 1 || IsFinalOnly(p.last) || p.value < 1 || p.value > maxV) continue;
                const size_t e = p.end;
                if (e < n && (s[e] == L'ん' || IsSmallOrLong(s[e]))) continue;  // ようかいごにんてい
                bool r;
                if (p.last == F_NI)  // ようかいごになった（要介護になった）は助詞の「に」
                    r = IsEnd(s, e) || MatchAny(s, e, L"でし|です|だっ|から|まで|とにんてい|とはんてい|としんだん|、|"
                                                      L"のひと|のかた|のはは|のちち|のそふ|のそぼ|のおや|のにんてい|のばあい|のとき|のりようしゃ") ||
                        (At(s, e, L"だ") && IsEnd(s, e + 1));
                else
                    r = IsEnd(s, e) || MatchAny(s, e, L"でし|です|だっ|から|まで|の|と|に|で|は|が|も|、") ||
                        (At(s, e, L"だ") && IsEnd(s, e + 1));
                if (r && MatchAny(s, e, L"にかん|にたい|につい|によ|のう|のん|のむ|のみ|のこ|のぼ|のせ|のり|のば|がい|がく|でき|では|でも|はん|ごご|ごはん"))
                    r = false;
                if (r) { b = &p; break; }
            }
            if (b) {
                out.push_back(Phrase{i, b->end, ToKanji(b->value, false), ToArabic(b->value)});
                lastEnd = static_cast<size_t>(-1); lastKind = -1; i = b->end;
                continue;
            }
        }

        // ---- 三分の一（分数）
        {
            const NumParse* bd = nullptr;
            const NumParse* bn = nullptr;
            std::vector<NumParse> numer;
            for (const auto& p : nums) {
                if (p.value < 2 || p.value > 10000 || IsSokuon(p.last) || p.last == F_YO || p.last == F_SHI || p.last == F_KU) continue;
                if (p.last == F_JUU && !At(s, p.end, L"ぶんの")) continue;
                if (!At(s, p.end, L"ぶんの")) continue;
                ParseNumerals(s, p.end + 3, numer);
                for (const auto& q : numer) {
                    if (q.value < 1 || q.value >= p.value || q.last == F_SHI || q.last == F_KU || q.last == F_YO || IsSokuon(q.last)) continue;
                    const size_t e = q.end;
                    if (e < n && (s[e] == L'ん' || IsSmallOrLong(s[e]))) continue;
                    // 右は助詞・数量の接尾だけ（じゅうぶんのごはん = 十分のご飯 は数ではない）
                    const bool r = IsEnd(s, e) ||
                                   (GetRight(s, e) >= 1 &&
                                    MatchAny(s, e, L"を|が|は|も|に|で|と|の|、|ほど|くらい|ぐらい|いじょう|いか|いない|だけ|しか|です|でし|だっ|まで|ずつ|ていど|じゃく|きょう")) ||
                                   (At(s, e, L"だ") && IsEnd(s, e + 1));
                    if (!r) continue;
                    if (MatchAny(s, e, L"がて|がい|がく|のう|もつ|にん|にち|にく|にお|にじ|には|では|でも|でき") && q.value == 2) continue;
                    if (!bn || q.end > bn->end) { bn = &q; bd = &p; }
                }
                if (bn) break;
            }
            if (bn) {
                const NumParse q = *bn;
                // 「じゅうぶんの」は十分（副詞）+ の と紛れるので、分子まで読めたときだけ
                std::wstring k = ToKanji(bd->value, bd->issen) + L"分の" + ToKanji(q.value, false);
                std::wstring a = ToArabic(bd->value) + L"分の" + ToArabic(q.value);
                out.push_back(Phrase{i, q.end, k, a});
                lastEnd = static_cast<size_t>(-1); lastKind = -1; i = q.end;
                continue;
            }
        }

        // ---- 数詞 + 助数詞
        bool found = false, skipped = false, particle = false;
        size_t bestEnd = 0, skipEnd = 0;
        Phrase best{};
        int bestKind = -1;
        const SV firstNi = L"に";
        for (const auto& p : nums) {
            for (const auto& c : kCounters) {
                const size_t len = MatchCounter(s, p.end, p, c);
                if (!len) continue;
                Cand cd{};
                cd.begin = i; cd.numEnd = p.end; cd.end = p.end + len; cd.np = p; cd.c = &c;
                cd.single = p.morphs == 1;
                cd.singleNi = cd.single && p.last == F_NI;
                cd.niHead = !cd.single && At(s, i, firstNi);
                const Decision D = Decide(s, cd, L);
                if (D.v == V_SKIP) { skipped = true; if (cd.end > skipEnd) skipEnd = cd.end; continue; }
                if (D.v == V_PARTICLE) { particle = true; continue; }
                if (D.v != V_ACCEPT) {
                    // 長い助数詞が文字として合ったのに退けられたら、その数詞では短い助数詞も試さない
                    // （じかん → じ、にちかん → にち を除く: それぞれの判定に任せる）
                    continue;
                }
                size_t e = cd.end;
                std::wstring ck = D.kanji ? D.kanji : c.kanji;
                // 目・半・建て
                if ((c.flags & F_ME) && MeLen(s, e)) {
                    if (!(ck == L"件")) { ck += L"目"; e += 1; }
                } else if ((c.flags & F_HAN) && HanLen(s, e)) {
                    ck += L"半"; e += 2;
                } else if (c.kind == K_DO && At(s, e, L"だい") && (IsEnd(s, e + 2) || MatchAny(s, e + 2, L"の|に|で|は|が|を|まで|から|だ|です|こうはん|ぜんはん"))) {
                    ck += L"台"; e += 2;
                } else if (gNum127 && c.kind == K_WARI && At(s, e, L"びき")) {
                    ck += L"引き"; e += 2;  // v1.2.7: 二割|びき (匹) -> 二割引き
                }
                if (!found || e > bestEnd) {
                    found = true;
                    bestEnd = e;
                    bestKind = c.kind;
                    const std::wstring nk = ToKanji(p.value, p.issen);
                    best.begin = i;
                    best.end = e;
                    best.kanji = nk + ck;
                    best.arabic = D.noArabic ? std::wstring() : ToArabic(p.value) + ck;
                    if (D.dai) {
                        const size_t dlen = 2;  // だい
                        best.begin = i - dlen;
                        best.kanji = L"第" + best.kanji;
                        if (!best.arabic.empty()) best.arabic = L"第" + best.arabic;
                    }
                }
                break;  // この数詞では最初に通った（= 最も長い）助数詞を採る
            }
        }
        if (found && !(skipped && skipEnd > bestEnd)) {
            // 三十八度五分
            if (bestKind == K_DO || ((gNum129 & 32) && bestKind == K_WARI && best.kanji.back() == L'割')) {  // (v1.2.9: 二割五分)
                static const DigitTok bu[] = {{L"いち", 1, F_ICHI}, {L"に", 2, F_NI}, {L"さん", 3, F_SAN}, {L"よん", 4, F_YON},
                                              {L"ご", 5, F_GO}, {L"ろく", 6, F_ROKU}, {L"なな", 7, F_NANA}, {L"しち", 7, F_SHICHI},
                                              {L"はち", 8, F_HACHI}, {L"きゅう", 9, F_KYUU}};
                for (const auto& t : bu) {
                    const SV y(t.y);
                    if (!At(s, best.end, y) || !At(s, best.end + y.size(), L"ぶ")) continue;
                    const size_t e = best.end + y.size() + 1;
                    if (e < n && (s[e] == L'ん' || IsSmallOrLong(s[e]))) continue;
                    if (!(IsEnd(s, e) || GetRight(s, e) >= 1 || MatchAny(s, e, L"あ|ま|く|ほ|で|だ"))) continue;
                    best.kanji += ToKanji(t.v, false) + L"分";
                    if (!best.arabic.empty()) best.arabic += std::to_wstring(t.v) + L"分";
                    best.end = e;
                    break;
                }
            }
            out.push_back(best);
            lastEnd = best.end; lastKind = bestKind; i = best.end;
            continue;
        }
        if (skipped) { i = skipEnd; lastEnd = static_cast<size_t>(-1); lastKind = -1; continue; }
        if (!particle) {
            for (const auto& p : nums)
                if (p.morphs >= 2 && p.end > tailBlock) tailBlock = p.end;
        }
        ++i;
    }
    return out;
}

// v1.2.8 (num128 bit 1): a quantity suffix right after a phrase belongs to it (三日|以上, 八日|以内, 九時|以降, 十五分|おき,
// 三か月|ぶり, 十分|置いて, 十二時|ね), and so does a prefix right before it (うち|一件, 丸々|一枚).
// Only ApplyNumberPhrases uses this; the lattice's numEnd (counterVerb) stays at the counter.
inline void AttachQuantitySuffixes(std::wstring_view sentenceReading, std::vector<Phrase>& phrases) {
    using namespace detail;
    const SV s = sentenceReading;
    for (size_t q = 0; q < phrases.size(); ++q) {
        Phrase& ph = phrases[q];
        if (ph.kanji.empty()) continue;
        // ... and a prefix right before it: うち（うち一件; 内一件 ではなく）・まるまる（丸々一枚; 〇〇 ではなく）
        {
            const size_t from = q > 0 ? phrases[q - 1].end : 0;
            const wchar_t* pre = nullptr;
            size_t plen = 0;
            if (ph.begin >= from + 4 && EndsAt(s, ph.begin, L"まるまる") && Boundary(s, ph.begin - 4)) { pre = L"丸々"; plen = 4; }
            else if (ph.begin >= from + 2 && EndsAt(s, ph.begin, L"うち") &&
                     (ph.begin == 2 || !IsHira(s[ph.begin - 3]) || s[ph.begin - 3] == L'の')) { pre = L"うち"; plen = 2; }
            if (pre) {
                ph.begin -= plen;
                ph.kanji = pre + ph.kanji;
                if (!ph.arabic.empty()) ph.arabic = pre + ph.arabic;
            }
        }
        const size_t e = ph.end;
        if (e >= s.size()) continue;
        const size_t limit = q + 1 < phrases.size() ? phrases[q + 1].begin : s.size();
        const wchar_t last = ph.kanji.back();
        const bool person = SV(L"人名匹頭羽").find(last) != SV::npos;                 // 三人いない
        const bool timePoint = SV(L"時日月年半分目週").find(last) != SV::npos;       // 九時以降（一回行こう ではなく）
        const bool span = SV(L"年月日間週分秒").find(last) != SV::npos;              // 三か月ぶり・十分置いて
        const wchar_t* add = nullptr;
        size_t len = 0;
        if (At(s, e, L"いじょう")) { add = L"以上"; len = 4; }
        else if (At(s, e, L"みまん")) { add = L"未満"; len = 3; }
        else if (At(s, e, L"いない") && !person) { add = L"以内"; len = 3; }
        else if (At(s, e, L"いか") && !MatchAny(s, e, L"いかが|いから|いかな|いかに|いかせ|いかれ|いかず|いかん|いかさ|いかし|いかす") &&
                 (IsEnd(s, e + 2) || MatchAny(s, e + 2, L"の|で|は|を|と|だ|です|でし|まで"))) { add = L"以下"; len = 2; }
        else if (At(s, e, L"いこう") && timePoint && !MatchAny(s, e + 3, L"よ|か|ね|ぜ|と|っ")) { add = L"以降"; len = 3; }
        // おき only for an interval (十五分おきに); 七時起き, 二十分置き、 are the verbs
        else if (At(s, e, L"おき") && last != L'時' && last != L'半' && MatchAny(s, e + 2, L"に|の|で|だ")) { add = L"おき"; len = 2; }
        else if (At(s, e, L"ぶり") && span) { add = L"ぶり"; len = 2; }                                  // 三か月|ぶり（ブリ）
        else if (MatchAny(s, e, L"おいて|おいた") == 3 && span) { add = s[e + 2] == L'て' ? L"置いて" : L"置いた"; len = 3; }  // 十分|おいて
        std::wstring addS;
        if (add) {
            addS = add;
        } else {
            // a sentence-final particle right after the phrase (東口に十二時|ね would stay 値)
            const size_t m = MatchAny(s, e, L"ね|よ|な|か|さ|よね|かな|だね|だよ|だな|だよね");
            if (m && IsEnd(s, e + m)) { addS.assign(s.substr(e, m)); len = m; }
        }
        if (addS.empty() || e + len > limit) continue;
        if (e + len < s.size() && IsSmallOrLong(s[e + len])) continue;
        ph.kanji += addS;
        if (!ph.arabic.empty()) ph.arabic += addS;
        ph.end = e + len;
    }
}

}  // namespace AddyNum
