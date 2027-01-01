#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <array>
#include <ctime>
#include <cmath>
#include <cstdio>
#include <unordered_map>
#include <unordered_set>
#include <algorithm>
#include <memory>
#include "Settings.h"
#include "MappedDict.h"
#include "TrendingDict.h"
#include "Vocab.h"
#include "Misread.h"
#include "Dialect132.h"
#include "Keep132.h"
#include "StatEngine.h"
#include "Honorific.h"
#include "Collocation.h"
#include "TopicTable.h"
#include "NumberPhrase.h"
#include "VerbSense.h"
#include "UsageTable.h"
#include "ContextModel.h"
#include "ShortPhrase.h"
#include "ShortPair136.h"
#include "GrammarRules137.h"
#include "SpellingCues.h"
#include "SpanRank137.h"
#include "Rank138.h"
#include "Endings137.h"
#include "Lexical138.h"
#define ADDY_RANK_138 1
#define ADDY_SPAN_137 1
#define ADDY_CUES_136 1
#define ADDY_SHORT_135 1
#define ADDY_POSITIONAL_CLAUSES 1
#include "RuleTrust.h"
#include "MixedEnglish.h"
#include "LearnedPrefs.h"
#include "KataSense.h" // v1.2.10
#include "Notation1210.h"
#include "HomoNoun.h"
#include "NounSense.h"
#include "Addy/Dictionary.h"

#ifndef FELANG_REQ_CONV
#define FELANG_REQ_CONV              0x00010000
#define FELANG_REQ_RECONV            0x00020000
#define FELANG_CMODE_MONORUBY        0x00000002
#define FELANG_CMODE_NOPRUNING       0x00000004
#define FELANG_CMODE_KATAKANAOUT     0x00000008
#define FELANG_CMODE_HIRAGANAOUT     0x00000000
#define FELANG_CMODE_HALFWIDTHOUT    0x00000010
#define FELANG_CMODE_FULLWIDTHOUT    0x00000020
#define FELANG_CMODE_MERGECAND       0x00001000
#define FELANG_CMODE_ROMAN           0x00002000
#define FELANG_CMODE_BESTFIRST       0x00004000
#define FELANG_CMODE_USENOREVWORDS   0x00008000
#define FELANG_CMODE_NONE            0x01000000
#define FELANG_CMODE_PLAURALCLAUSE   0x02000000
#define FELANG_CMODE_SINGLECONVERT   0x04000000
#define FELANG_CMODE_AUTOMATIC       0x08000000
#define FELANG_CMODE_PHRASEPREDICT   0x10000000
#define FELANG_CMODE_CONVERSATION    0x20000000
#define FELANG_CMODE_NOINVISIBLECHAR 0x40000000
#endif

#pragma pack(push, 1)
struct ADDY_WDD {
    WORD wDispPos;
    union { WORD wReadPos; WORD wCompPos; };
    WORD cchDisp;
    union { WORD cchRead; WORD cchComp; };
    DWORD WDD_nReserve1;
    WORD nPos;
    WORD fPhrase : 1;
    WORD fAutoCorrect : 1;
    WORD fNumericPrefix : 1;
    WORD fUserRegistered : 1;
    WORD fUnknown : 1;
    WORD fRecentUsed : 1;
    WORD : 10;
    VOID* pReserved;
};

struct ADDY_MORRSLT {
    DWORD dwSize;
    WCHAR* pwchOutput;
    WORD cchOutput;
    union { WCHAR* pwchRead; WCHAR* pwchComp; };
    union { WORD cchRead; WORD cchComp; };
    WORD* pchInputPos;
    WORD* pchOutputIdxWDD;
    union { WORD* pchReadIdxWDD; WORD* pchCompIdxWDD; };
    WORD* paMonoRubyPos;
    ADDY_WDD* pWDD;
    INT cWDD;
    VOID* pPrivate;
    WCHAR BLKBuff[1];
};
#pragma pack(pop)

static const IID ADDY_IID_IFELanguage = {
    0x019f7152, 0xe6db, 0x11d0, { 0x83, 0xc3, 0x00, 0xc0, 0x4f, 0xdd, 0xb8, 0x2e }
};

struct IAddyFELanguage : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Open() = 0;
    virtual HRESULT STDMETHODCALLTYPE Close() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetJMorphResult(
        DWORD dwRequest, DWORD dwCMode, INT cwchInput,
        const WCHAR* pwchInput, DWORD* pfCInfo, ADDY_MORRSLT** ppResult) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetConversionModeCaps(DWORD* pdwCaps) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPhonetic(BSTR string, LONG start, LONG length, BSTR* phonetic) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetConversion(BSTR string, LONG start, LONG length, BSTR* result) = 0;
};

struct CandidateItem {
    std::wstring text;
    std::wstring annotation;
    bool isUserWord = false;
    bool isAutoEnglish = false;
    bool isAutoCorrected = false;
    bool isLearned = false;
};

class RomajiConverter {
public:
    RomajiConverter() { InitTable(); }

    void Feed(wchar_t ch, std::wstring& romajiBuf, std::wstring& outKana,
              const std::wstring& punctMode = L"jp", bool preferHalfPeriod = false) const {
        if (ch >= L'A' && ch <= L'Z') {
            ch = (wchar_t)(ch - L'A' + L'a');
        }

        // v1.2.0-pre.13 (sim): "zz" is first a normal sokuon (っ + pending z) so that guzzu -> ぐっず (グッズ),
        // jazzu -> じゃっず. Only when NO vowel follows does it become the zz=々 shortcut (hitozz -> ひと々).
        if (romajiBuf == L"z" && !outKana.empty() && outKana.back() == L'っ' &&
            ch != L'a' && ch != L'i' && ch != L'u' && ch != L'e' && ch != L'o' && ch != L'y') {
            outKana.back() = L'々';
            romajiBuf.clear();
        }

        // Google IME / Mozc classic Z-key symbol shortcuts! (expanded in v1.2.0-pre.10: z0..z9, zz=々 via the rule above)
        if (romajiBuf == L"z") {
            const wchar_t* zSym = nullptr;
            switch (ch) {
                case L'h': zSym = L"←"; break;
                case L'j': zSym = L"↓"; break;
                case L'k': zSym = L"↑"; break;
                case L'l': zSym = L"→"; break;
                case L'.': zSym = L"…"; break;
                case L',': zSym = L"‥"; break;
                case L'-': zSym = L"〜"; break;
                case L'/': zSym = L"・"; break;
                case L'[': zSym = L"『"; break;
                case L']': zSym = L"』"; break;
                case L'(': zSym = L"（"; break;
                case L')': zSym = L"）"; break;
                case L'<': zSym = L"≪"; break;
                case L'>': zSym = L"≫"; break;
                case L':': zSym = L"："; break;
                case L';': zSym = L"；"; break;
                case L'~': zSym = L"〜"; break;
                case L'!': zSym = L"‼"; break;
                case L'?': zSym = L"⁉"; break;
                case L'0': zSym = L"〇"; break;
                case L'1': zSym = L"①"; break;
                case L'2': zSym = L"②"; break;
                case L'3': zSym = L"③"; break;
                case L'4': zSym = L"④"; break;
                case L'5': zSym = L"⑤"; break;
                case L'6': zSym = L"⑥"; break;
                case L'7': zSym = L"⑦"; break;
                case L'8': zSym = L"⑧"; break;
                case L'9': zSym = L"⑨"; break;
            }
            if (zSym) {
                romajiBuf.clear();
                outKana += zSym;
                return;
            }
        }

        // Digits are ALWAYS half-width!
        if (ch >= L'0' && ch <= L'9') {
            FlushPendingN(romajiBuf, outKana);
            outKana += ch;
            return;
        }

        bool prevIsDigit = (!outKana.empty() && outKana.back() >= L'0' && outKana.back() <= L'9');
        bool hasAnyDigit = prevIsDigit;
        if (!hasAnyDigit) {
            for (wchar_t kc : outKana) {
                if (kc >= L'0' && kc <= L'9') { hasAnyDigit = true; break; }
            }
        }
        // IRONCLAD RULE: Whenever composition contains ANY digit (e.g. v1.0.0, 3.14), '.' is ALWAYS half-width '.'!
        bool useHalfPeriod = preferHalfPeriod || hasAnyDigit || punctMode == L"en" || punctMode == L"mixed";
        bool useHalfComma = preferHalfPeriod || prevIsDigit || punctMode == L"en";

        // Explicit Mozc / MS-IME "n'" -> "ん" (e.g. shin'ya -> しんや, tan'i -> たんい)
        if (romajiBuf == L"n" && ch == L'\'') {
            romajiBuf.clear();
            outKana += L"ん";
            return;
        }

        if (ch == L'-') { FlushPendingN(romajiBuf, outKana); outKana += (prevIsDigit ? L"-" : L"ー"); return; }
        if (ch == L'.') { FlushPendingN(romajiBuf, outKana); outKana += (useHalfPeriod ? L"." : L"。"); return; }
        if (ch == L',') { FlushPendingN(romajiBuf, outKana); outKana += (useHalfComma ? L"," : L"、"); return; }
        if (ch == L'+' || ch == L'*' || ch == L'=' || ch == L'(' || ch == L')' || ch == L'^' || ch == L'%') {
            FlushPendingN(romajiBuf, outKana);
            outKana += ch;
            return;
        }
        if (ch == L'[') { FlushPendingN(romajiBuf, outKana); outKana += L"「"; return; }
        if (ch == L']') { FlushPendingN(romajiBuf, outKana); outKana += L"」"; return; }
        if (ch == L'/') { FlushPendingN(romajiBuf, outKana); outKana += (prevIsDigit ? L"/" : L"・"); return; }
        if (ch == L'!') { FlushPendingN(romajiBuf, outKana); outKana += L"！"; return; }
        if (ch == L'?') { FlushPendingN(romajiBuf, outKana); outKana += L"？"; return; }

        if (ch < L'a' || ch > L'z') {
            FlushPendingN(romajiBuf, outKana);
            outKana += ch;
            return;
        }

        if (romajiBuf == L"n" && ch != L'a' && ch != L'i' && ch != L'u' && ch != L'e' && ch != L'o' && ch != L'y' && ch != L'n') {
            outKana += L"ん";
            romajiBuf.clear();
        }

        if (romajiBuf.size() == 1 && romajiBuf[0] == ch && ch != L'a' && ch != L'i' && ch != L'u' && ch != L'e' && ch != L'o' && ch != L'n') {
            outKana += L"っ";
            return;
        }

        romajiBuf += ch;

        auto it = _table.find(romajiBuf);
        if (it != _table.end()) {
            outKana += it->second;
            romajiBuf.clear();
            return;
        }

        if (IsPrefix(romajiBuf)) {
            return;
        }

        std::wstring last(1, ch);
        auto it2 = _table.find(last);
        if (it2 != _table.end()) {
            outKana += romajiBuf.substr(0, romajiBuf.size() - 1);
            outKana += it2->second;
            romajiBuf.clear();
        } else if (IsPrefix(last)) {
            outKana += romajiBuf.substr(0, romajiBuf.size() - 1);
            romajiBuf = last;
        } else {
            outKana += romajiBuf;
            romajiBuf.clear();
        }
    }

    void FlushPendingN(std::wstring& romajiBuf, std::wstring& outKana) const {
        if (romajiBuf == L"n") {
            outKana += L"ん";
            romajiBuf.clear();
        } else if (romajiBuf == L"z" && !outKana.empty() && outKana.back() == L'っ') {
            outKana.back() = L'々'; // trailing "zz" -> 々 shortcut
            romajiBuf.clear();
        } else if (!romajiBuf.empty()) {
            outKana += romajiBuf;
            romajiBuf.clear();
        }
    }

    void RebuildFromRaw(const std::wstring& rawAscii, std::wstring& outKana, std::wstring& outRomajiBuf,
                        const std::wstring& punctMode = L"jp", bool preferHalfPeriod = false) const {
        outKana.clear();
        outRomajiBuf.clear();
        for (wchar_t c : rawAscii) {
            Feed(c, outRomajiBuf, outKana, punctMode, preferHalfPeriod);
        }
    }

    // Returns true if ASCII string cleanly converts to pure Hiragana (no leftover ASCII chars)
    bool ConvertsCleanlyToKana(const std::wstring& ascii, std::wstring& outKana) const {
        if (ascii.empty()) return false;
        std::wstring buf;
        outKana.clear();
        for (wchar_t c : ascii) {
            if (!((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || c == L'-')) return false;
            Feed(c, buf, outKana);
        }
        FlushPendingN(buf, outKana);
        if (outKana.empty()) return false;
        for (wchar_t c : outKana) {
            if ((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z')) return false;
        }
        return true;
    }

    static std::wstring HiraganaToKatakana(const std::wstring& s) {
        std::wstring out;
        out.reserve(s.size());
        for (wchar_t c : s) {
            if (c >= 0x3041 && c <= 0x3096) out += (wchar_t)(c + 0x60);
            else out += c;
        }
        return out;
    }

    static std::wstring HiraganaToHalfKatakana(const std::wstring& s) {
        static const wchar_t* kHalfKataMap[] = {
            // 0x30A1 (ァ) .. 0x30F4 (ヴ)
            L"ｧ", L"ｱ", L"ｨ", L"ｲ", L"ｩ", L"ｳ", L"ｪ", L"ｴ", L"ｫ", L"ｵ",
            L"ｶ", L"ｶﾞ", L"ｷ", L"ｷﾞ", L"ｸ", L"ｸﾞ", L"ｹ", L"ｹﾞ", L"ｺ", L"ｺﾞ",
            L"ｻ", L"ｻﾞ", L"ｼ", L"ｼﾞ", L"ｽ", L"ｽﾞ", L"ｾ", L"ｾﾞ", L"ｿ", L"ｿﾞ",
            L"ﾀ", L"ﾀﾞ", L"ﾁ", L"ﾁﾞ", L"ｯ", L"ﾂ", L"ﾂﾞ", L"ﾃ", L"ﾃﾞ", L"ﾄ", L"ﾄﾞ",
            L"ﾅ", L"ﾆ", L"ﾇ", L"ﾈ", L"ﾉ",
            L"ﾊ", L"ﾊﾞ", L"ﾊﾟ", L"ﾋ", L"ﾋﾞ", L"ﾋﾟ", L"ﾌ", L"ﾌﾞ", L"ﾌﾟ",
            L"ﾍ", L"ﾍﾞ", L"ﾍﾟ", L"ﾎ", L"ﾎﾞ", L"ﾎﾟ",
            L"ﾏ", L"ﾐ", L"ﾑ", L"ﾒ", L"ﾓ",
            L"ｬ", L"ﾔ", L"ｭ", L"ﾕ", L"ｮ", L"ﾖ",
            L"ﾗ", L"ﾘ", L"ﾙ", L"ﾚ", L"ﾛ",
            L"ﾜ", L"ﾜ", L"ｲ", L"ｴ", L"ｦ", L"ﾝ", L"ｳﾞ"
        };
        std::wstring out;
        out.reserve(s.size() * 2);
        for (wchar_t c : s) {
            if (c >= 0x3041 && c <= 0x3094) c = (wchar_t)(c + 0x60);
            if (c >= 0x30A1 && c <= 0x30F4) {
                out += kHalfKataMap[c - 0x30A1];
            } else if (c == L'ー') {
                out += L'ｰ';
            } else if (c == L'。') {
                out += L'｡';
            } else if (c == L'、') {
                out += L'､';
            } else if (c == L'「') {
                out += L'｢';
            } else if (c == L'」') {
                out += L'｣';
            } else if (c == L'・') {
                out += L'･';
            } else {
                out += c;
            }
        }
        return out;
    }

    static std::wstring CycleAsciiCase(const std::wstring& s, int mode) {
        std::wstring out;
        out.reserve(s.size());
        bool capNext = true;
        for (wchar_t c : s) {
            if (mode == 0) {
                if (c >= L'A' && c <= L'Z') out += (wchar_t)(c - L'A' + L'a');
                else out += c;
            } else if (mode == 1) {
                if (c >= L'a' && c <= L'z') out += (wchar_t)(c - L'a' + L'A');
                else out += c;
            } else {
                if ((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z')) {
                    if (capNext) {
                        out += (c >= L'a' && c <= L'z') ? (wchar_t)(c - L'a' + L'A') : c;
                        capNext = false;
                    } else {
                        out += (c >= L'A' && c <= L'Z') ? (wchar_t)(c - L'A' + L'a') : c;
                    }
                } else {
                    out += c;
                    if (c == L' ' || c == L'-' || c == L'_') capNext = true;
                }
            }
        }
        return out;
    }

    static std::wstring AsciiToFullWidth(const std::wstring& s) {
        std::wstring out;
        out.reserve(s.size());
        for (wchar_t c : s) {
            if (c >= 0x21 && c <= 0x7E) out += (wchar_t)(c + 0xFEE0);
            else if (c == L' ') out += 0x3000;
            else out += c;
        }
        return out;
    }

private:
    std::unordered_map<std::wstring, std::wstring> _table;
    std::unordered_set<std::wstring> _prefixes;

    void Add(const wchar_t* r, const wchar_t* k) {
        std::wstring rs(r);
        _table[rs] = k;
        for (size_t i = 1; i < rs.size(); ++i) _prefixes.insert(rs.substr(0, i));
    }

    bool IsPrefix(const std::wstring& s) const { return _prefixes.find(s) != _prefixes.end(); }

    void InitTable() {
        Add(L"a", L"あ"); Add(L"i", L"い"); Add(L"u", L"う"); Add(L"e", L"え"); Add(L"o", L"お");
        Add(L"ka", L"か"); Add(L"ki", L"き"); Add(L"ku", L"く"); Add(L"ke", L"け"); Add(L"ko", L"こ");
        Add(L"sa", L"さ"); Add(L"si", L"し"); Add(L"shi", L"し"); Add(L"su", L"す"); Add(L"se", L"せ"); Add(L"so", L"そ");
        Add(L"ta", L"た"); Add(L"ti", L"ち"); Add(L"chi", L"ち"); Add(L"tu", L"つ"); Add(L"tsu", L"つ"); Add(L"te", L"て"); Add(L"to", L"と");
        Add(L"na", L"な"); Add(L"ni", L"に"); Add(L"nu", L"ぬ"); Add(L"ne", L"ね"); Add(L"no", L"の");
        Add(L"ha", L"は"); Add(L"hi", L"ひ"); Add(L"hu", L"ふ"); Add(L"fu", L"ふ"); Add(L"he", L"へ"); Add(L"ho", L"ほ");
        Add(L"ma", L"ま"); Add(L"mi", L"み"); Add(L"mu", L"む"); Add(L"me", L"め"); Add(L"mo", L"も");
        Add(L"ya", L"や"); Add(L"yu", L"ゆ"); Add(L"yo", L"よ");
        Add(L"ra", L"ら"); Add(L"ri", L"り"); Add(L"ru", L"る"); Add(L"re", L"れ"); Add(L"ro", L"ろ");
        Add(L"wa", L"わ"); Add(L"wo", L"を"); Add(L"nn", L"ん"); Add(L"xn", L"ん");
        Add(L"ga", L"が"); Add(L"gi", L"ぎ"); Add(L"gu", L"ぐ"); Add(L"ge", L"げ"); Add(L"go", L"ご");
        Add(L"za", L"ざ"); Add(L"zi", L"じ"); Add(L"ji", L"じ"); Add(L"zu", L"ず"); Add(L"ze", L"ぜ"); Add(L"zo", L"ぞ");
        Add(L"da", L"だ"); Add(L"di", L"ぢ"); Add(L"du", L"づ"); Add(L"de", L"で"); Add(L"do", L"ど");
        Add(L"ba", L"ば"); Add(L"bi", L"び"); Add(L"bu", L"ぶ"); Add(L"be", L"べ"); Add(L"bo", L"ぼ");
        Add(L"pa", L"ぱ"); Add(L"pi", L"ぴ"); Add(L"pu", L"ぷ"); Add(L"pe", L"ぺ"); Add(L"po", L"ぽ");

        Add(L"kya", L"きゃ"); Add(L"kyu", L"きゅ"); Add(L"kyo", L"きょ");
        Add(L"sya", L"しゃ"); Add(L"syu", L"しゅ"); Add(L"syo", L"しょ");
        Add(L"sha", L"しゃ"); Add(L"shu", L"しゅ"); Add(L"sho", L"しょ"); Add(L"she", L"しぇ");
        Add(L"tya", L"ちゃ"); Add(L"tyu", L"ちゅ"); Add(L"tyo", L"ちょ");
        Add(L"cha", L"ちゃ"); Add(L"chu", L"ちゅ"); Add(L"cho", L"ちょ"); Add(L"che", L"ちぇ");
        Add(L"cya", L"ちゃ"); Add(L"cyu", L"ちゅ"); Add(L"cyo", L"ちょ");
        Add(L"nya", L"にゃ"); Add(L"nyu", L"にゅ"); Add(L"nyo", L"にょ");
        Add(L"hya", L"ひゃ"); Add(L"hyu", L"ひゅ"); Add(L"hyo", L"ひょ");
        Add(L"mya", L"みゃ"); Add(L"myu", L"みゅ"); Add(L"myo", L"みょ");
        Add(L"rya", L"りゃ"); Add(L"ryu", L"りゅ"); Add(L"ryo", L"りょ");
        Add(L"gya", L"ぎゃ"); Add(L"gyu", L"ぎゅ"); Add(L"gyo", L"ぎょ");
        Add(L"zya", L"じゃ"); Add(L"zyu", L"じゅ"); Add(L"zyo", L"じょ");
        Add(L"ja", L"じゃ"); Add(L"ju", L"じゅ"); Add(L"jo", L"じょ"); Add(L"je", L"じぇ");
        Add(L"jya", L"じゃ"); Add(L"jyu", L"じゅ"); Add(L"jyo", L"じょ");
        Add(L"bya", L"びゃ"); Add(L"byu", L"びゅ"); Add(L"byo", L"びょ");
        Add(L"pya", L"ぴゃ"); Add(L"pyu", L"ぴゅ"); Add(L"pyo", L"ぴょ");

        Add(L"fa", L"ふぁ"); Add(L"fi", L"ふぃ"); Add(L"fe", L"ふぇ"); Add(L"fo", L"ふぉ");
        Add(L"fwa", L"ふぁ"); Add(L"fwi", L"ふぃ"); Add(L"fwu", L"ふぅ"); Add(L"fwe", L"ふぇ"); Add(L"fwo", L"ふぉ");
        Add(L"fya", L"ふゃ"); Add(L"fyu", L"ふゅ"); Add(L"fyo", L"ふょ");
        Add(L"va", L"ゔぁ"); Add(L"vi", L"ゔぃ"); Add(L"vu", L"ゔ"); Add(L"ve", L"ゔぇ"); Add(L"vo", L"ゔぉ");
        Add(L"vya", L"ゔゃ"); Add(L"vyu", L"ゔゅ"); Add(L"vyo", L"ゔょ");
        Add(L"wi", L"うぃ"); Add(L"we", L"うぇ"); Add(L"wha", L"うぁ"); Add(L"whi", L"うぃ"); Add(L"whe", L"うぇ"); Add(L"who", L"うぉ");
        Add(L"wyi", L"ゐ"); Add(L"wye", L"ゑ"); Add(L"ye", L"いぇ"); Add(L"yi", L"い");
        Add(L"tha", L"てゃ"); Add(L"thi", L"てぃ"); Add(L"thu", L"てゅ"); Add(L"the", L"てぇ"); Add(L"tho", L"てょ");
        Add(L"dha", L"でゃ"); Add(L"dhi", L"でぃ"); Add(L"dhu", L"でゅ"); Add(L"dhe", L"でぇ"); Add(L"dho", L"でょ");
        Add(L"twa", L"とぁ"); Add(L"twi", L"とぃ"); Add(L"twu", L"とぅ"); Add(L"twe", L"とぇ"); Add(L"two", L"とぉ");
        Add(L"dwa", L"どぁ"); Add(L"dwi", L"どぃ"); Add(L"dwu", L"どぅ"); Add(L"dwe", L"どぇ"); Add(L"dwo", L"どぉ");
        Add(L"tsa", L"つぁ"); Add(L"tsi", L"つぃ"); Add(L"tse", L"つぇ"); Add(L"tso", L"つぉ");
        Add(L"ca", L"か"); Add(L"ci", L"し"); Add(L"cu", L"く"); Add(L"ce", L"せ"); Add(L"co", L"こ");
        Add(L"qa", L"くぁ"); Add(L"qi", L"くぃ"); Add(L"qu", L"く"); Add(L"qe", L"くぇ"); Add(L"qo", L"くぉ");
        Add(L"kwa", L"くぁ"); Add(L"gwa", L"ぐぁ");
        Add(L"dya", L"ぢゃ"); Add(L"dyi", L"ぢぃ"); Add(L"dyu", L"ぢゅ"); Add(L"dye", L"ぢぇ"); Add(L"dyo", L"ぢょ");
        Add(L"kyi", L"きぃ"); Add(L"kye", L"きぇ"); Add(L"gyi", L"ぎぃ"); Add(L"gye", L"ぎぇ");
        Add(L"syi", L"しぃ"); Add(L"sye", L"しぇ"); Add(L"zyi", L"じぃ"); Add(L"zye", L"じぇ");
        Add(L"jyi", L"じぃ"); Add(L"jye", L"じぇ"); Add(L"tyi", L"ちぃ"); Add(L"tye", L"ちぇ");
        Add(L"cyi", L"ちぃ"); Add(L"cye", L"ちぇ"); Add(L"nyi", L"にぃ"); Add(L"nye", L"にぇ");
        Add(L"hyi", L"ひぃ"); Add(L"hye", L"ひぇ"); Add(L"byi", L"びぃ"); Add(L"bye", L"びぇ");
        Add(L"pyi", L"ぴぃ"); Add(L"pye", L"ぴぇ"); Add(L"myi", L"みぃ"); Add(L"mye", L"みぇ");
        Add(L"ryi", L"りぃ"); Add(L"rye", L"りぇ");

        Add(L"xa", L"ぁ"); Add(L"xi", L"ぃ"); Add(L"xu", L"ぅ"); Add(L"xe", L"ぇ"); Add(L"xo", L"ぉ");
        Add(L"la", L"ぁ"); Add(L"li", L"ぃ"); Add(L"lu", L"ぅ"); Add(L"le", L"ぇ"); Add(L"lo", L"ぉ");
        Add(L"xyi", L"ぃ"); Add(L"lyi", L"ぃ"); Add(L"xye", L"ぇ"); Add(L"lye", L"ぇ");
        Add(L"xya", L"ゃ"); Add(L"xyu", L"ゅ"); Add(L"xyo", L"ょ");
        Add(L"lya", L"ゃ"); Add(L"lyu", L"ゅ"); Add(L"lyo", L"ょ");
        Add(L"xtu", L"っ"); Add(L"xtsu", L"っ"); Add(L"ltu", L"っ"); Add(L"ltsu", L"っ");
        Add(L"xwa", L"ゎ"); Add(L"lwa", L"ゎ");
        Add(L"xka", L"ヵ"); Add(L"lka", L"ヵ"); Add(L"xke", L"ヶ"); Add(L"lke", L"ヶ");
    }
};

// Addy is embedded in both the resident server and the IME fallback.
// Keep the old name available to the dictionary training and replay tools.
using DictionaryEngine = Addy::Engine;
class Addy::Engine : private Addy::Dictionary {
public:
    Engine() {
        InitFallbackBuiltInDict();
        InitEnglishDict();
    }

    ~Engine() {
        ReleaseMsIme();
    }

    void ReleaseMsIme() {
        if (_feLang) {
            _feLang->Close();
            _feLang->Release();
            _feLang = nullptr;
        }
        _feLangAttempted = false;
    }

    void EnsureLoaded(HINSTANCE hInst = nullptr) {
        if (!_systemDictLoaded) {
            OpenMappedDicts(hInst);
            _systemDictLoaded = true;
        }
        ReloadUserDictIfChanged();
        ReloadLearningIfChanged();
    }

    using ProfileVersions = std::array<uint64_t,4>;
    ProfileVersions RefreshPersonalFiles() {
        // Use the same throttled checks for cached and fresh requests.
        ReloadUserDictIfChanged();
        ReloadLearningIfChanged();
        ReloadCandPrefsIfChanged();
        const auto stamp = [](FILETIME t) {
            return (uint64_t(t.dwHighDateTime) << 32) | t.dwLowDateTime;
        };
        return {stamp(_lastDictWrite),stamp(_lastLearnWrite),stamp(_lastBigramWrite),stamp(_lastPrefWrite)};
    }

    struct LearningStat {
        int count = 0;
        int64_t lastTs = 0;
        std::wstring instead; // v1.2.10: the spelling shown first that the user turned down for this one ("" = committed as shown)
    };

    void RebuildRankedLearningForReading(const std::wstring& reading) {
        auto it = _learningStats.find(reading);
        if (it == _learningStats.end() || it->second.empty()) {
            _learningDict.erase(reading);
            return;
        }
        int64_t now = (int64_t)std::time(nullptr);
        struct RankedItem {
            std::wstring surface;
            int64_t score;
            int64_t lastTs;
        };
        std::vector<RankedItem> items;
        items.reserve(it->second.size());
        for (const auto& kv : it->second) {
            int64_t ageSec = (now > kv.second.lastTs) ? (now - kv.second.lastTs) : 0;
            // Recency bonus: up to +8000 for just-picked items, decaying smoothly over 30 days
            int64_t recencyBonus = 0;
            if (ageSec < 3600) recencyBonus = 8000;
            else if (ageSec < 86400) recencyBonus = 5000;
            else if (ageSec < 86400 * 7) recencyBonus = 2500;
            else if (ageSec < 86400 * 30) recencyBonus = 1000;
            // Frequency (count * 10000) + Recency bonus
            int64_t score = (int64_t)kv.second.count * 10000 + recencyBonus;
            items.push_back({ kv.first, score, kv.second.lastTs });
        }
        // Sort ascending so .rbegin() / .back() is the #1 highest-ranked candidate!
        std::sort(items.begin(), items.end(), [](const RankedItem& a, const RankedItem& b) {
            if (a.score != b.score) return a.score < b.score;
            return a.lastTs < b.lastTs;
        });
        if (items.size() > 12) {
            items.erase(items.begin(), items.begin() + (items.size() - 12));
        }
        NoteDynKeyLen(reading.size());
        auto& vec = _learningDict[reading];
        vec.clear();
        vec.reserve(items.size());
        for (const auto& item : items) vec.push_back(item.surface);
    }

    // Strict Learning Hygiene Guard: NEVER learn typos, leftover ASCII, symbols, or forced Katakana!
    static bool IsSafeToLearn(const std::wstring& reading, const std::wstring& surface) {
        if (reading.size() < 2 || reading.size() > 16) return false;
        if (surface.empty() || surface.size() > 24 || surface == reading) return false;
        for (wchar_t c : reading) {
            if (!((c >= 0x3041 && c <= 0x3096) || c == L'ー')) {
                return false; // Reject leftover ASCII romaji typos, digits, punctuation, garbled inputs!
            }
        }
        // Reject learning forced Katakana on natural everyday Hiragana words (e.g. ちゃんと->チャント, だから->ダカラ)
        if (IsNaturalHiraganaWord(reading) && IsPureKatakanaWord(surface) && !HasLoanwordMarker(surface)) {
            return false;
        }
        return true;
    }

    // v1.2.10: `instead` = the first candidate, when the user took another one (see LearnedPrefs.h).
    // Returns whether anything was stored.
    bool RecordLearning(const std::wstring& reading, const std::wstring& surface, const std::wstring& prevContext = L"", const std::wstring& instead = L"") {
        const bool chosen = Learn1210(1) && !instead.empty() && instead != surface && AddyLearn::SafeChoice(reading, surface) &&
                            !(ContainsAnyDigit(surface) && IsDynamicTimeKeyword(reading)); // (きょう -> 2026/12/22 is wrong tomorrow)
        if (Learn1210(1) && !chosen && !Learn1210(16)) return false; // (accepted as shown: nothing to learn)
        if (!chosen && !IsSafeToLearn(reading, surface)) return false;
        ReloadLearningIfChanged(true);
        if (!prevContext.empty() && prevContext.size() <= 16) {
            NoteDynKeyLen(reading.size());
            _bigramLearn[prevContext][reading] = surface;
            if (chosen) _bigramChosen[prevContext][reading] = surface;
            if (_bigramLearn.size() > 2048) {
                _bigramLearn.erase(_bigramLearn.begin());
            }
            // Persist 2-word bigram learning to %LOCALAPPDATA%\AddyIME\bigram_learning.tsv
            std::wstring bpath = SettingsManager::GetBigramLearningPath();
            HANDLE hb = CreateFileW(bpath.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (hb != INVALID_HANDLE_VALUE) {
                std::string bline = SettingsManager::WideToUtf8(prevContext) + "\t" +
                                    SettingsManager::WideToUtf8(reading) + "\t" +
                                    SettingsManager::WideToUtf8(surface) + (chosen ? "\t1\n" : "\n");
                DWORD bw = 0;
                WriteFile(hb, bline.c_str(), (DWORD)bline.size(), &bw, nullptr);
                CloseHandle(hb);
                WIN32_FILE_ATTRIBUTE_DATA bfad = {};
                if (GetFileAttributesExW(bpath.c_str(), GetFileExInfoStandard, &bfad)) {
                    _lastBigramWrite = bfad.ftLastWriteTime;
                }
            }
        }
        int64_t now = (int64_t)std::time(nullptr);
        auto& st = _learningStats[reading][surface];
        st.count += 1;
        st.lastTs = now;
        if (chosen) st.instead = instead;
        _prefsDirty = true; _mixed.kind = -1;
        RebuildRankedLearningForReading(reading);

        // Persist to %LOCALAPPDATA%\AddyIME\learning.tsv (4-column format: reading\tsurface\tcount\tunixTs)
        std::wstring path = SettingsManager::GetLearningPath();
        HANDLE hFile = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hFile != INVALID_HANDLE_VALUE) {
            std::string line = SettingsManager::WideToUtf8(reading) + "\t" + SettingsManager::WideToUtf8(surface) +
                               "\t1\t" + std::to_string(now) + (chosen ? "\t" + SettingsManager::WideToUtf8(instead) : std::string()) + "\n";
            DWORD written = 0;
            WriteFile(hFile, line.c_str(), (DWORD)line.size(), &written, nullptr);
            CloseHandle(hFile);
            WIN32_FILE_ATTRIBUTE_DATA fad = {};
            if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad)) {
                _lastLearnWrite = fad.ftLastWriteTime;
            }
        }
        return true;
    }

    // Auto-Unlearn on Undo (Ctrl+BS): Immediately erases a mistaken commit from memory & disk!
    void UnlearnEntry(const std::wstring& reading, const std::wstring& surface, const std::wstring& prevContext = L"") {
        if (reading.empty() || surface.empty()) return;
        ReloadLearningIfChanged(true);
        bool changedUni = false;
        auto sit = _learningStats.find(reading);
        if (sit != _learningStats.end()) {
            auto s2 = sit->second.find(surface);
            if (s2 != sit->second.end()) {
                if (s2->second.count > 1) {
                    s2->second.count -= 1;
                } else {
                    sit->second.erase(s2);
                }
                if (sit->second.empty()) {
                    _learningStats.erase(sit);
                    _learningDict.erase(reading);
                } else {
                    RebuildRankedLearningForReading(reading);
                }
                changedUni = true;
                _prefsDirty = true; _mixed.kind = -1;
            }
        }
        if (changedUni) SaveLearning1210();
        if (!prevContext.empty()) ForgetPairs138(reading, surface, prevContext);
    }
    void SaveLearning1210() {
        {
            std::wstring path = SettingsManager::GetLearningPath();
            std::string out;
            for (const auto& kv : _learningStats) {
                for (const auto& sv : kv.second) {
                    out += SettingsManager::WideToUtf8(kv.first) + "\t" +
                           SettingsManager::WideToUtf8(sv.first) + "\t" +
                           std::to_string(sv.second.count) + "\t" +
                           std::to_string(sv.second.lastTs) + (sv.second.instead.empty() ? std::string() : "\t" + SettingsManager::WideToUtf8(sv.second.instead)) + "\n";
                }
            }
            HANDLE hFile = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (hFile != INVALID_HANDLE_VALUE) {
                DWORD written = 0;
                if (!out.empty()) WriteFile(hFile, out.c_str(), (DWORD)out.size(), &written, nullptr);
                CloseHandle(hFile);
                WIN32_FILE_ATTRIBUTE_DATA fad = {};
                if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad)) _lastLearnWrite = fad.ftLastWriteTime;
            }
        }
    }
    // Remove only the affected rows. The append-only file may contain
    // other choices that are no longer present in the bounded memory map.
    // Empty surface means reset a reading, empty previous means all contexts.
    void ForgetPairs138(const std::wstring& reading, const std::wstring& surface, const std::wstring& previous) {
        const auto forget = [&](auto& pairs) {
            for (auto b=pairs.begin(); b!=pairs.end();) {
                if (previous.empty() || b->first==previous) {
                    const auto r=b->second.find(reading);
                    if (r!=b->second.end() && (surface.empty() || r->second==surface)) b->second.erase(r);
                }
                if (b->second.empty()) b=pairs.erase(b);
                else ++b;
            }
        };
        forget(_bigramChosen);
        forget(_bigramLearn);
        const auto path=SettingsManager::GetBigramLearningPath();
        std::string in, kept;
        if (!ReadProfileFile(path,in) || in.empty()) return;
        const auto key=SettingsManager::WideToUtf8(reading);
        const auto word=SettingsManager::WideToUtf8(surface);
        const auto left=SettingsManager::WideToUtf8(previous);
        std::string_view rest(in);
        while (!rest.empty()) {
            const auto nl=rest.find('\n');
            const auto n=nl==rest.npos ? rest.size() : nl+1;
            auto row=rest.substr(0,n);
            const auto a=row.find('\t');
            const auto b=a==row.npos ? row.npos : row.find('\t',a+1);
            const bool match=b!=row.npos && row.substr(a+1,b-a-1)==key &&
                (left.empty() || row.substr(0,a)==left) &&
                (word.empty() || row.substr(b+1,row.find_first_of("\t\r\n",b+1)-b-1)==word);
            if (!match) kept.append(row.data(),row.size());
            rest.remove_prefix(n);
        }
        if (kept.size()==in.size()) return;
        // Leave the original intact on a short write. Do not recreate it if
        // the profile has just been cleared from the settings window.
        const auto tmp=path+L"."+std::to_wstring(GetCurrentProcessId())+L"."+std::to_wstring(GetTickCount64())+L".tmp";
        HANDLE f=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if (f==INVALID_HANDLE_VALUE) return;
        DWORD written=0;
        const bool ok=kept.empty() || (WriteFile(f,kept.data(),(DWORD)kept.size(),&written,nullptr) && written==kept.size());
        CloseHandle(f);
        WIN32_FILE_ATTRIBUTE_DATA attr{};
        if (!ok || !GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&attr) ||
            CompareFileTime(&attr.ftLastWriteTime,&_lastBigramWrite)!=0 ||
            !ReplaceFileW(path.c_str(),tmp.c_str(),nullptr,0,nullptr,nullptr)) {
            DeleteFileW(tmp.c_str());
            return;
        }
        _lastBigramWrite={};
        ReloadBigramLearningIfChanged();
    }

    bool OpenMappedDictsFromPaths(const std::wstring& jpBinPath, const std::wstring& enBinPath,
                                  const std::wstring& netBinPath = L"", const std::wstring& extraBinPath = L"",
                                  const std::wstring& lmBinPath = L"", const std::wstring& statBinPath = L"") {
        _contextWork134.Clear();
        _spanWork137.Clear();
        _glyphWork138.Clear();
        const bool loaded = OpenFiles(jpBinPath, enBinPath, netBinPath, extraBinPath, lmBinPath, statBinPath);
        _systemDictLoaded = true;
        return loaded;
    }

    // Read-only access. No personal entries or history are exposed.
    const Addy::Dictionary& GetDictionary() const { return *this; }

    // v1.2.1: statistical whole-sentence model (addy_stat.bin). When the file is absent the engine behaves
    // exactly like v1.2.0.
    bool HasStatModel() const { return _mappedStat.IsOpen(); }
    size_t GetStatWordCount() const { return _mappedStat.IsOpen() ? (size_t)_mappedStat.TokenCount() : 0; }
    const MappedStatDict& StatModel() const { return _mappedStat; }

    // Words the statistical model does not know but Addy does: user dictionary, learned clauses, curated new words.
    void CollectStatExtras(const std::wstring& reading, std::vector<StatExtraWord>& out, bool enableLearning = true) const {
        out.clear();
        const size_t n = reading.size();
        const bool hasUser = !_userDict.empty();
        const bool hasLearn = enableLearning && !_learningDict.empty() && !Learn1210(1);
        std::wstring sub;
        for (size_t i = 0; i < n; ++i) {
            if (!StatLattice::IsHiragana(reading[i])) continue;
            bool trendAlive = true;
            const size_t maxLen = std::min<size_t>(n - i, std::max<size_t>((hasUser || hasLearn) ? _maxDynKeyLen : 0, 16));
            for (size_t len = 1; len <= maxLen; ++len) {
                if (len > 16 && !hasUser && !hasLearn) break;
                sub.assign(reading, i, len);
                if (hasUser) {
                    auto uit = _userDict.find(sub);
                    if (uit != _userDict.end() && !uit->second.empty()) {
                        StatExtraWord e;
                        e.start = i; e.len = len; e.surface = uit->second.back().text;
                        e.cost = 1500 - (int)len * 500; e.source = StatLattice::SRC_USER;
                        out.push_back(std::move(e));
                    }
                }
                if (hasLearn && len >= 2) {
                    auto lit = _learningDict.find(sub);
                    if (lit != _learningDict.end() && !lit->second.empty()) {
                        StatExtraWord e;
                        e.start = i; e.len = len; e.surface = lit->second.back();
                        e.cost = 2600 - (int)len * 400; e.source = StatLattice::SRC_LEARN;
                        out.push_back(std::move(e));
                    }
                }
                if (len >= 2 && trendAlive) {
                    const auto* te = AddyTrending::FindEx(std::wstring_view(reading.data() + i, len), trendAlive);
                    if (te && !te->ambiguous) {
                        std::wstring prim(te->primary);
                        if (!prim.empty() && !IsSymbolOnly(prim) && !HasSymbolChar(prim)) {
                            // Skip when the model already knows this very word (it then has a real cost and POS).
                            bool known = false;
                            uint32_t cnt = 0;
                            const AddyStatToken* toks = _mappedStat.Lookup(sub, cnt);
                            for (uint32_t k = 0; k < cnt && !known; ++k) known = (_mappedStat.Surface(toks[k]) == prim);
                            if (!known) {
                                StatExtraWord e;
                                e.start = i; e.len = len; e.surface = std::move(prim);
                                e.cost = 4300 - (int)std::min<size_t>(len, 8) * 150; e.source = StatLattice::SRC_EXTRA;
                                out.push_back(std::move(e));
                            }
                        }
                    }
                }
            }
        }
    }

    // v1.2.8 (vocab128): every curated everyday word (Vocab.h) whose reading occurs in a Hiragana run of `reading`.
    // more: the words of v1.3.1 (vocab131)
    static void CollectVocabExtras(const std::wstring& reading, std::vector<StatExtraWord>& out, bool more = false) {
        const size_t n = reading.size();
        for (size_t i = 0; i + 1 < n; ++i) {
            if (!StatLattice::IsHiragana(reading[i])) continue;
            for (size_t len = 2; i + len <= n && len <= 24; ++len) {
                if (!StatLattice::IsHiragana(reading[i + len - 1])) break;
                bool alive = false;
                const auto r = AddyVocab::Find(std::wstring_view(reading.data() + i, len), alive, more, reading, i);
                for (const AddyVocab::Entry* p = r.first; p != r.second; ++p) {
                    if ((p->rid == 2 && !_dict131) || p->rid == 3) continue; // (3: the model knows the word)
                    StatExtraWord e;
                    e.start = i; e.len = len; e.surface = p->surface; e.lid = p->lid; e.rid = p->rid;
                    e.cost = more ? -1 : 0; e.source = StatLattice::SRC_VOCAB; // the cost is StatLattice::VocabCost's
                    out.push_back(std::move(e));
                }
                if (!alive) break;
            }
        }
    }

    static void CollectInitialisms134(const std::wstring& reading, std::vector<StatExtraWord>& out, int cost) {
        const std::wstring_view text(reading);
        for (size_t i = 0; i + 4 <= text.size(); ++i) {
            const auto* term = AddyVocab::Initialism134(text.substr(i));
            if (!term) continue;
            StatExtraWord e;
            e.start = i;
            e.len = std::wcslen(term->reading);
            e.surface = term->surface;
            e.lid = term->lid;
            e.rid = term->rid;
            e.cost = cost;
            e.source = StatLattice::SRC_VOCAB;
            out.push_back(std::move(e));
        }
    }

    // v1.3.1 (ADDY_TUNE keep131, 0 = off): `was` has a word of Vocab131.inc at its reading and `now` has lost it (樋口一葉 -> ひ口一葉,
    // 俵万智 -> 田原町): a rule for spelling or homophones does not know such a word. any = words of every length, else 5 Kana and more.
    static bool LosesWord131(const std::wstring& reading, const std::wstring& was, const std::wstring& now, bool any) {
        for (size_t i = 0; i + 1 < reading.size(); ++i) {
            for (size_t len = 2; i + len <= reading.size() && len <= 24; ++len) {
                bool alive = false;
                const auto r = AddyVocab::Find(std::wstring_view(reading.data() + i, len), alive, true);
                if (any || len >= 5) for (const AddyVocab::Entry* p = r.first; p != r.second; ++p)
                    if (p->rid != 3 && was.find(p->surface) != std::wstring::npos && now.find(p->surface) == std::wstring::npos) return true;
                if (!alive) break;
            }
        }
        return false;
    }

    // v1.2.11 (misread1211): `text` has a word of Misread.h at a wrong reading that `reading` has.
    bool MisreadIn1211(const std::wstring& reading, const std::wstring& text) const {
        if (!Tune(L"misread1211", 1)) return false;
        for (size_t i = 0; i + 1 < reading.size(); ++i) {
            for (size_t len = 2; i + len <= reading.size() && len <= 12; ++len) {
                bool alive = false;
                const auto r = AddyMisread::Find(std::wstring_view(reading.data() + i, len), alive);
                for (const AddyMisread::Entry* p = r.first; p != r.second; ++p) if (text.find(p->surface) != std::wstring::npos) return true;
                if (!alive) break;
            }
        }
        return false;
    }

    // v1.2.11 (misread1211): every word of Misread.h whose wrong reading occurs in `reading`.
    static void CollectMisreadExtras(const std::wstring& reading, int extra, std::vector<StatExtraWord>& out) {
        const size_t n = reading.size();
        for (size_t i = 0; i + 1 < n; ++i) {
            for (size_t len = 2; i + len <= n && len <= 12; ++len) {
                bool alive = false;
                const auto r = AddyMisread::Find(std::wstring_view(reading.data() + i, len), alive);
                for (const AddyMisread::Entry* p = r.first; p != r.second; ++p) {
                    StatExtraWord e;
                    e.start = i; e.len = len; e.surface = p->surface; e.lid = p->lid; e.rid = p->rid;
                    e.cost = p->cost + extra; e.source = StatLattice::SRC_VOCAB;
                    out.push_back(std::move(e));
                }
                if (!alive) break;
            }
        }
    }

    // v1.3.2 (dialect132): every word of Dialect132.h whose reading occurs in `reading`; like words of the model (SRC_DICT). They come
    // after the listed words, whose cost depends on what the model itself has (StatLattice::VocabCost).
    static void CollectDialectExtras(const std::wstring& reading, int extra, std::vector<StatExtraWord>& out) {
        const size_t n = reading.size();
        for (size_t i = 0; i < n; ++i) {
            const bool head = i == 0 || std::wstring_view(L"、。！？!?,. 　").find(reading[i - 1]) != std::wstring_view::npos;
            for (size_t len = 1; i + len <= n && len <= 12; ++len) {
                bool alive = false;
                const auto r = AddyDialect::Find(std::wstring_view(reading.data() + i, len), alive);
                for (const AddyDialect::Entry* p = r.first; p != r.second; ++p) {
                    if (!head && (p->lid == 2591 || p->lid == 2593)) continue;               // せやけど, んだな: conjunctions and interjections stand first
                    if (p->lid == 423 && p->reading[0] == L'ね' && i && reading[i - 1] == L'た') continue; // 生まれた年 is not 生まれた + ねん (行ってん)
                    StatExtraWord e;
                    e.start = i; e.len = len; e.surface = p->surface; e.lid = p->lid; e.rid = p->rid;
                    e.cost = p->cost + extra; e.source = StatLattice::SRC_DICT;
                    out.push_back(std::move(e));
                }
                if (!alive) break;
            }
        }
    }

    // Tunables of the statistical engine integration (public so the simulator can sweep them).
    struct StatTuning {
        // MS-IME 併用: a region where MS-IME's rendering costs at least this much more than the model's own best
        // path is replaced by the model's rendering. (1 << 30 = never override MS-IME.)
        int overrideMargin = 1 << 30;
        bool overrideUnreachable = false; // also override when the model cannot produce MS-IME's rendering at all
        bool hintWhenMsUnknown = false;   // give the model's rendering to clauses MS-IME returned no text for
        bool singleClauseHint = true;     // hint even when the whole reading is one clause
        // Known weak spots of the model, where MS-IME keeps its rendering whatever the margin:
        bool keepMsMoreKanji = true;      // the model wrote fewer kanji (会った -> あった, お願いします -> おねがいします)
        bool keepMsInflected = true;      // the model chose a bare kanji noun for MS-IME's inflected word (買いたい -> 解体)
        bool keepMsNoDigit = true;        // the model introduced Arabic digits (四月 -> 4月)
        int filterBypassMargin = 1 << 30; // from this margin on the three filters above no longer protect the base
        bool keepBaseDigits = true;       // the base wrote Arabic digits, the model Kanji numerals (10分 -> 十分): keep
        // Extra margin required when the two renderings are the same words in the same places and only the spelling
        // of a homophone differs (引く / 弾く): there the margin is nothing but the word-frequency prior.
        int swapExtraMargin = 0;
        bool useCollocations = true;      // rule G41: the collocation table decides between homophones
        // bit 1: the partner word may stand anywhere earlier in the sentence (not only next to the clause);
        // bit 2: anywhere later (measured: no effect, off).
        int collocationTopic = 1;
        // ある / ない / なる / する / いる as the partner do not replace one Kanji word by another (地震が|あり -> 自信が).
        bool collocationLightGuard = true;
        // MS-IME off (or MS-IME gave nothing): Addy's own lattice stays the base and the model overrides the regions
        // whose rendering costs at least overrideMarginAddy more than its own; false = the model alone decides.
        bool addyBase = true;
        int overrideMarginAddy = 500;     // 30,400-sentence sim, MS-IME off: 200 - 1500 measured, DEV best at 500
        bool addyFilters = false;         // apply the weak-spot filters to Addy's own lattice too (measured: worse)
        // Words Addy's lattice chose because of the word before them are not overridden:
        // bit 1 = contextual-homophone table (ギターを|弾く, 薬が|効く), bit 2 = LM bigram.
        // (bit 1: no change on the 30,400-sentence sim, 9 legacy test sentences restored; bit 2: slightly worse.)
        int lockContextWords = 1;
        // The whole reading is ONE word of Addy's own lattice (a single-word conversion, no sentence context):
        // 0 = the model may replace it like any other region, 1 = not when the model does not know Addy's word at
        // all (くろーど -> Claude, かーそる -> Cursor stay), 2 = never (single words exactly as in v1.2.0).
        int singleWordPolicy = 1;
        // The same for both bases at clause level: the contextual-homophone table, given the previous clause, names
        // exactly the base's rendering of a clause (音楽を|聴く, ギターを|弾く).
        bool lockContextClauses = true;
        // Addy's lattice took a Kanji spelling from its curated LM and the model only prefers the Kana notation of the
        // same word (夜ご飯 -> 夜ごはん, 何か -> なにか, 気付か -> 気づか): keep Addy's, below notationBypassMargin.
        // Measured: off. It also keeps Addy's mistakes that look the same (母似合った vs 母にあった): -98 sentences on the
        // 30,400-sentence sim for 7 legacy test sentences.
        bool keepCuratedNotation = false;
        int notationBypassMargin = 1 << 30;
        // A rendering of Addy's own lattice that the model cannot produce at all (行な割れました, もうに取と) is replaced:
        // 57 sentences fixed, none broken on the 30,400-sentence sim.
        bool overrideUnreachableAddy = true;
        // MS-IME 併用, three-way arbitration: M = MS-IME's rendering, A = what Addy alone would write (its own lattice
        // corrected by the model, the MS-IME-off result), S = the model's best path. Regions are cut where M's and A's
        // clause boundaries coincide; in a region where the two differ, A replaces M when
        //   A is the model's own best rendering there and M costs at least triMarginAgree more, or
        //   A is not the model's best, but M costs at least triMarginOwn more than A.
        // (1 << 30 = that rule is off; all off = MS-IME's rendering always stays, as in v1.2.0.)
        // Measured on the DEV sample (5,949 sentences, MS-IME on, base 5,821): agree >= 0 / 300 / 600 / 1000 / 1500
        // alone = 5,872 / 5,871 / 5,865 / 5,845 / 5,842; all rules together (300 / 300 / 600) = 5,887; with the
        // final collocation table, the particle guard and agree >= 200 = 5,896.
        int triMarginAgree = 200;
        int triMarginOwn = 300;
        // The same as triMarginAgree for a region where the model had to correct Addy's own lattice first and that
        // lattice differed from MS-IME too (all three differ: only the model stands behind A).
        int triMarginStat = 600;
        // M cannot be produced by the model at all (ヒャッキン, 頼長先): bit 1 = replace by an A that Addy's own lattice
        // and the model agree on, bit 2 = by an A of Addy's own that the model can produce, bit 4 = by an A the model
        // corrected.
        int triUnreachable = 5;
        // Weak-spot filters for the three-way rule: bit 1 = A has fewer Kanji than M, bit 2 = A is a bare Kanji noun
        // where M is inflected, bit 4 = A introduces Arabic digits.
        int triFilters = 7;
        // From this margin on the filters no longer protect MS-IME's rendering (後妻確認 -> ご再確認, 午前|中二 -> 午前中に).
        int triFilterBypass = 3000;
        // A's region holds a word Addy's lattice chose from its contextual-homophone / curated phrase tables
        // (歯医者に|行く): replace M whatever the margin (0 = off, 1 = on).
        int triTrustContext = 1;
        // M and A write the same text but A cuts it into more clauses (きんようびはいけない / きんようびは|いけない):
        // take A's clauses, so that the per-clause rules and the collocation table see the words (0 = off, 1 = on).
        int triResegment = 1;
        // A reads the は (or the ら of たら) that ends one of MS-IME's clauses as the first kana of the next word
        // (お寺は|混んでいた -> お寺|運んでいた, 昨日は|医者に -> 昨日|歯医者に, 行ったら|医者に -> 行った|来社に):
        // MS-IME's reading stays.
        bool triKeepParticle = true;
    } statTuning;

    // v1.2.3 experiment switches by name (simulator only: ADDY_TUNE). Returns false for an unknown name.
    std::unordered_map<std::wstring, int> tuneExtra;
    bool SetTuneByName(const std::wstring& name, int value) { tuneExtra[name] = value; return true; }
    int Tune(const wchar_t* name, int dflt) const {
        if (tuneExtra.empty()) return dflt;
        auto it = tuneExtra.find(name);
        return it == tuneExtra.end() ? dflt : it->second;
    }

    // 2 -> 二, 10 -> 十, 25 -> 二十五, 120 -> 百二十 (each run of ASCII / full-width digits, up to 4 digits).
    static std::wstring DigitsToKanjiNumerals(const std::wstring& text) {
        auto digit = [](wchar_t c) { return (c >= L'0' && c <= L'9') ? c - L'0' : ((c >= 0xFF10 && c <= 0xFF19) ? c - 0xFF10 : -1); };
        static const wchar_t kNum[] = L"〇一二三四五六七八九";
        static const wchar_t kUnit[] = {0, L'十', L'百', L'千'};
        std::wstring out;
        for (size_t i = 0; i < text.size();) {
            if (digit(text[i]) < 0) { out.push_back(text[i++]); continue; }
            size_t j = i;
            while (j < text.size() && digit(text[j]) >= 0) ++j;
            const size_t len = j - i;
            if (len > 4 || (len > 1 && digit(text[i]) == 0)) {
                for (size_t k = i; k < j; ++k) out.push_back(kNum[digit(text[k])]);
            } else if (len == 1) {
                out.push_back(kNum[digit(text[i])]);
            } else {
                for (size_t k = i; k < j; ++k) {
                    const int d = digit(text[k]);
                    const size_t pos = j - 1 - k;
                    if (d == 0) continue;
                    if (!(d == 1 && pos > 0)) out.push_back(kNum[d]);
                    if (pos > 0) out.push_back(kUnit[pos]);
                }
            }
            i = j;
        }
        return out;
    }

    struct StatArbRecord { std::wstring reading, ms, stat; int margin = 0; bool usedStat = false; char kind = 'X'; int use = 0, costDiff = 0, need = 0; };
    std::vector<StatArbRecord> statArbLog; // filled per SegmentIntoClauses() call when statArbLogOn
    bool statArbLogOn = false;
    // Three-way log: one record per region where MS-IME and Addy's own result differ.
    struct TriRecord { std::wstring reading, ms, addy, stat; int marginMs = 0, marginAddy = 0; bool usedAddy = false; char why = '-'; bool addyCtx = false; int use = 0, costDiff = 0; };
    std::vector<TriRecord> triLog;
    bool triLogOn = false;
    // v1.2.11, for the simulators: what each pass of Convert() made of the first candidate of a clause (before: the sentence
    // conversion's text or the pass before), and what the usage table says for `now` against `was` within the sentence
    // (ctx, > 0 = for `now`) and by themselves (own).
    // v1.2.11 (nota1211 bit 2): is what a notation rule changed, `was` -> `now`, one of the words of Undo1211.inc?
    bool KeepsSpelling1211(const std::wstring& was, const std::wstring& now) const {
        if (!(Tune(L"nota1211", 0x7fffffff) & 2)) return false;
        static const std::unordered_set<std::wstring> kUndo = {
#include "Undo1211.inc"
        };
        const auto kanji = [](wchar_t c) { return (c >= 0x4E00 && c <= 0x9FFF) || c == L'々'; };
        size_t i = 0, j = 0;
        const size_t n = (std::min)(was.size(), now.size());
        while (i < n && was[i] == now[i]) ++i;
        while (j < n - i && was[was.size() - 1 - j] == now[now.size() - 1 - j]) ++j;
        while (i > 0 && kanji(was[i - 1])) --i;
        while (j > 0 && kanji(was[was.size() - j])) --j;
        return kUndo.count(was.substr(i, was.size() - i - j) + L"\t" + now.substr(i, now.size() - i - j)) > 0;
    }

    // v1.2.11 (nota1211 bit 1): is the Kanji run `run`, read `rd`, a surname with 君 / 様 or a place with 市 / 駅 after it?
    bool NameRun1211(const std::wstring& run, const std::wstring& rd) const {
        for (size_t a = 1; a < run.size(); ++a) {
            if (std::wstring_view(L"君様氏殿家邸宅駅市町村区県郡寺川山湖島城港橋通坂台池浜崎沢谷原野店校院局署館園荘").find(run[a]) == std::wstring_view::npos) continue;
            for (size_t j = 1; j < rd.size(); ++j) if (IsProper1211(rd.substr(0, j), std::wstring_view(run).substr(0, a))) return true;
        }
        return false;
    }
    bool IsProper1211(const std::wstring& rd, std::wstring_view text) const {
        uint32_t cnt = 0;
        const AddyStatToken* toks = _mappedStat.Lookup(rd, cnt);
        for (uint32_t q = 0; toks && q < cnt; ++q) if (_mappedStat.GroupOf(toks[q].lid) == MappedStatDict::G_PROPER && _mappedStat.Surface(toks[q]) == text) return true;
        return false;
    }

    // v1.2.11: how much more the statistical model asks for x than for y, two texts of the same clause by themselves.
    // 99999 = it cannot write x, -99999 = it cannot write y, 88888 = neither.
    int ModelGap1211(const std::wstring& reading, const std::wstring& x, const std::wstring& y) const {
        if (!_mappedStat.IsOpen() || reading.empty() || reading.size() > 60) return 88888;
        StatLattice lat;
        if (!lat.Build(_mappedStat, reading, {})) return 88888;
        const int a = lat.ConstrainedCost(0, reading.size(), x), b = lat.ConstrainedCost(0, reading.size(), y);
        const bool noA = a >= StatLattice::kInf, noB = b >= StatLattice::kInf;
        return noA && noB ? 88888 : noA ? 99999 : noB ? -99999 : a - b;
    }
    struct PassRecord { std::wstring reading, pass, was, now; double ctx = 0, own = 0; int model = 0, odds = 99999; }; // odds: RankOdds1211 * 1000, 99999 = unknown
    std::vector<PassRecord> passLog;
    bool passLogOn = false;
    mutable AddyTrust::Kind _polishRule = AddyTrust::Other; // v1.2.11: the kind of rule PolishTopCandidate used last

    // v1.2.10 (ADDY_TUNE use1210, bits; 0 = all off; needs addy_use.bin): 1 = the model's best sentence is chosen among its
    // cheapest ones with the usage table (RankByUsage), 2 / 4 = the usage table takes part where Addy's own lattice / MS-IME
    // and the model differ (ArbitrateMsWithStat), 8 = where MS-IME and Addy differ (ArbitrateMsWithAddy).
    // 64 = a reading that is rare for the spelling counts against it (RareWord).
    // Only for sentences: a word typed alone (one clause for the model or for the other side) says nothing the table
    // could judge (高知 / 高地, いかが / 以下が, 企業庁 / 企業長).
    // ... unless the words before it were just committed (leftText).
    bool UseOn(int bit, size_t clauses, size_t otherClauses = 1 << 20) const {
        return _mappedUse.IsOpen() && (Tune(L"use1210", 0x7fffffff) & bit) != 0 &&
               std::min(clauses, otherClauses) + (UseLeft().empty() ? 0 : 1) >= (size_t)Tune(L"useMinClauses", 2);
    }

    // The text committed right before this conversion (set by the caller; a sentence is often typed and converted clause by
    // clause), as far as it belongs to the same sentence. use1210 bit 16.
    std::wstring leftText;
    // v1.2.11: the same text piece by piece, as it was committed, each with its reading (empty: the readings are not known). Of the
    // sentence that is being typed only: a piece that ends a sentence ends what matters before it.
    struct LeftPiece { std::wstring text, reading; };
    std::vector<LeftPiece> leftPieces;
    bool leftWhole = true; // the first piece begins the sentence
    bool leftSurfaceOnly138 = false; // caller supplied text but no readings at all
    static constexpr wchar_t kPiece = L'\x1F'; // between two pieces, in the text as well as in the readings
    static constexpr const wchar_t* kSentenceMarks = L"。！？!?\n";
    void ClearLeft() { leftText.clear(); leftPieces.clear(); leftWhole = true; leftSurfaceOnly138=false; }
    void SetLeft(const std::wstring& text, const std::wstring& reading) {
        ClearLeft();
        leftSurfaceOnly138=!text.empty() && reading.empty();
        const auto cut = [](const std::wstring& s) {
            std::vector<std::wstring> v(1);
            for (const wchar_t c : s) if (c == kPiece) v.emplace_back(); else v.back() += c;
            return v;
        };
        std::vector<std::wstring> t = cut(text), r = cut(reading);
        size_t from = 0;
        if (Tune(L"use1210", 0x7fffffff) & 128) for (size_t k = 0; k + 1 < t.size(); ++k) if (SentenceEnds(t[k])) from = k + 1;
        for (size_t k = from; k < t.size(); ++k) {
            const size_t end = t[k].find_last_of(kSentenceMarks);
            if (end != std::wstring::npos) from = k;
        }
        bool known = t.size() == r.size();
        for (size_t k = from; k < t.size(); ++k) {
            const size_t end = t[k].find_last_of(kSentenceMarks);
            if (end != std::wstring::npos) {
                t[k].erase(0, end + 1);
                if (known) {
                    const size_t e = r[k].find_last_of(kSentenceMarks);
                    if (e == std::wstring::npos) known = false; else r[k].erase(0, e + 1);
                }
            }
            leftText += t[k];
            if (known && t[k].empty() != r[k].empty()) known = false;
            if (known && !t[k].empty()) leftPieces.push_back({ t[k], r[k] });
        }
        if (!known) leftPieces.clear();
        for (size_t n = leftText.size(); n > 40 && leftPieces.size() > 1;) { n -= leftPieces[0].text.size(); leftPieces.erase(leftPieces.begin()); leftWhole = false; }
    }
    std::wstring_view UseLeft() const {
        const int bits = Tune(L"use1210", 0x7fffffff);
        if (leftText.empty() || (bits & 16) == 0) return {};
        std::wstring_view l(leftText);
        const size_t end = l.find_last_of(L"。！？!?\n");
        if (end != std::wstring_view::npos) l.remove_prefix(end + 1);
        if ((bits & 128) && SentenceEnds(l)) return {};
        if (l.size() > 40) l.remove_prefix(l.size() - 40);
        return l;
    }
    // use1210 bit 128: in messages many people write no 。. A text that ends like a sentence (届きました, 行くね, ありがとう, 昨日の会議は長かった)
    // is one, and what is typed next begins a new one. A verb or adjective in the plain form may as well stand before a noun
    // (昨日買った|本): it ends a sentence only when the text before it is long (useEndLong characters).
    bool SentenceEnds(std::wstring_view l) const {
        auto ends = [&](std::wstring_view w) { return l.size() >= w.size() && l.substr(l.size() - w.size()) == w; };
        while (!l.empty() && std::wstring_view(L"ー〜～…・♪☆★wｗ笑)）( （").find(l.back()) != std::wstring_view::npos) l.remove_suffix(1);
        if (l.empty()) return false;
        for (const auto w : {L"はい", L"うん", L"うんうん", L"ううん", L"いいえ", L"いえ", L"了解", L"そっか", L"わかった", L"分かった", L"いいよ", L"OK", L"ok"}) if (l == w) return true;
        for (const auto w : {L"ありがとう", L"おはよう", L"おやすみ", L"ごめん", L"おめでとう", L"なるほど", L"こんにちは", L"こんばんは", L"かな"}) if (ends(w)) return true;
        if (l.back() == L'ね' || l.back() == L'よ') return true;
        if (l.back() == L'か' && l.size() > 1) l.remove_suffix(1); // ですか, ますか, でしょうか
        for (const auto w : {L"です", L"ます", L"でした", L"ました", L"ません", L"でしょう", L"ましょう", L"ください", L"下さい", L"なさい"}) if (ends(w)) return true;
        return (int)l.size() >= Tune(L"useEndLong", 10) && std::wstring_view(L"ただるうくすつぬぶむぐい").find(l.back()) != std::wstring_view::npos;
    }

    // A text for the usage table. `inner` marks the characters of a dictionary word after its first one: once the word has
    // begun they are no surprise. So each of them costs at most useCapIn (tenths of a nat), any other character at most
    // useCap: a word or name the texts never show (忍耐, 内職, 上野場所, 花京院) must not lose to pieces of everyday words
    // (人体, ない|食, 上の|場所, か|教員) - how rare it is, the model's own cost already says. Two spellings of the same words
    // (あせも / 汗疹, わさび / 山葵, から / 殻) are compared without that: there the texts are the evidence.
    // v1.2.11: `words` = the words of the text where they are known (lid >= 0, with their reading), else pieces of plain text.
    // v1.3.1: `w` is one of the words of Vocab131.inc (the ranker has a weight for them)
    inline static bool _terms131 = true; // ADDY_TUNE vocab131
    inline static bool _dict131 = true;  // ADDY_TUNE dict131: the dictionary words of Vocab131.inc (rid 2)
    static uint8_t Term131(const AddyRank::Word& w) {
        if (!_terms131 || w.reading.size() < 2 || w.lid < 12 || (w.lid > 12 && w.lid < 1841)) return 0;
        bool alive = false;
        const auto r = AddyVocab::Find(w.reading, alive, true);
        for (const AddyVocab::Entry* p = r.first; p != r.second; ++p) if (w.surface == p->surface && p->rid != 3) return p->rid == 2 ? 2 : 1;
        return 0;
    }
    // 1 = a word of the lists whose reading is no everyday expression (not a "careful" one, rid 1); 2 = a word of the lists that the model has and
    // writes so when it stands alone, without an everyday rival (褥瘡: rid 3).
    static int Sure131(std::wstring_view reading, std::wstring_view surface) {
        if (!_terms131 || reading.size() < 3) return 0;
        bool alive = false;
        const auto r = AddyVocab::Find(reading, alive, true);
        for (const AddyVocab::Entry* p = r.first; p != r.second; ++p) if (surface == p->surface) return p->rid == 4 ? 1 : reading.size() < 4 ? 0 : p->rid == 3 ? 2 : p->rid != 1; // (4: a name chosen by hand, of 3 Kana too)
        return 0;
    }
    // ... how much more of the ranker's preference for them (term131, known131) the words of y have than those of x, in a part of the text (in % of it)
    double SureGap131(const std::wstring& reading, const StatLattice& lat, const std::vector<StatWord>& x, const std::vector<StatWord>& y, size_t a, size_t b, int percent) const {
        if (!percent || !_terms131) return 0.0;
        const int term = Tune(L"term131", 3000), known = Tune(L"known131", 2000), like131 = Tune(L"like131", 30), rival131 = Tune(L"rival131", 0);
        const auto sum = [&](const std::vector<StatWord>& words) {
            int all = 0;
            lat.EachListed(words, [&](int node, std::wstring_view rd, std::wstring_view s) { // (also one that reaches into the text around it: 夏油|傑)
                const size_t from = lat.StartOf(node);
                if (from >= b || from + rd.size() <= a || Sure131(rd, s) != 1) return;
                const int like = lat.LikePhrase(node);
                all += term * std::min((like & 1) ? like131 : 100, (like & 4) ? rival131 : 100) / 100;
            });
            for (const auto& w : words) if (w.start >= a && w.end <= b && w.end <= reading.size() && Sure131(std::wstring_view(reading).substr(w.start, w.end - w.start), w.surface) == 2) all += known;
            return all;
        };
        return (sum(y) - sum(x)) * (percent / 100.0);
    }
    // v1.3.1 (ADDY_TUNE parts131): a compound of Vocab131.inc in the words of the model (落語協会 = 落語 | 協会, 二人介助 = 二人 | 介助). The ranker knows
    // these from the texts, the compound itself hardly ever; empty where the model cannot write it.
    struct Part131 { uint8_t kana, chars; uint16_t lid; };
    const std::vector<Part131>& Parts131(std::wstring_view reading, std::wstring_view surface) const {
        std::wstring key(reading);
        key += L'\t';
        key += surface;
        if (_parts131.size() > 4096) _parts131.clear();
        const auto f = _parts131.try_emplace(std::move(key));
        std::vector<Part131>& out = f.first->second;
        const size_t n = reading.size(), m = surface.size();
        if (!f.second || n > 40 || m > 40) return out;
        struct At { int cost = 1 << 29; uint8_t kana = 0, chars = 0; uint16_t lid = 0; };
        std::vector<At> best((n + 1) * (m + 1));
        const auto at = [&](size_t i, size_t j) -> At& { return best[i * (m + 1) + j]; };
        at(0, 0).cost = 0;
        std::wstring sub;
        for (size_t i = 0; i < n; ++i) for (size_t j = 0; j < m; ++j) {
            const int here = at(i, j).cost;
            if (here >= 1 << 29) continue;
            for (size_t len = 1; i + len <= n; ++len) {
                if (len == n) break; // (not the word itself)
                sub.assign(reading.substr(i, len));
                uint32_t cnt = 0;
                const AddyStatToken* t = _mappedStat.Lookup(sub, cnt);
                for (uint32_t k = 0; t && k < cnt; ++k) {
                    const std::wstring_view s = _mappedStat.Surface(t[k]);
                    if (s.empty() || j + s.size() > m || surface.compare(j, s.size(), s) != 0) continue;
                    At& to = at(i + len, j + s.size());
                    const int c = here + t[k].cost + 2500;
                    if (c < to.cost) to = { c, (uint8_t)len, (uint8_t)s.size(), t[k].lid };
                }
            }
        }
        if (at(n, m).cost >= 1 << 29) return out;
        for (size_t i = n, j = m; i > 0;) {
            const At& x = at(i, j);
            out.push_back({ x.kana, x.chars, x.lid });
            i -= x.kana;
            j -= x.chars;
        }
        std::reverse(out.begin(), out.end());
        return out;
    }
    mutable std::unordered_map<std::wstring, std::vector<Part131>> _parts131;
    inline static bool _splitTerms131 = true; // ADDY_TUNE parts131
    // One word of a path for the ranker.
    void AddRankWord(std::vector<AddyRank::Word>& w, std::wstring_view reading, std::wstring_view surface, uint16_t lid) const {
        w.push_back({ reading, surface, lid });
        const uint8_t term = Term131(w.back());
        if (!term) return;
        if (_splitTerms131) {
            const auto& p = Parts131(reading, surface);
            if (p.size() >= 2) {
                w.pop_back();
                size_t i = 0, j = 0;
                for (const Part131& x : p) {
                    w.push_back({ reading.substr(i, x.kana), surface.substr(j, x.chars), x.lid });
                    if (!i) { w.back().term = term; w.back().whole = (uint8_t)reading.size(); }
                    i += x.kana;
                    j += x.chars;
                }
                return;
            }
        }
        w.back().term = term;
    }
    struct UseText {
        struct Piece { size_t at, len, readAt, readLen; int lid; };
        std::wstring text, read;
        std::string inner;
        std::vector<Piece> words;
        void Add(std::wstring_view s, bool word = false, int lid = -1, std::wstring_view reading = {}) {
            const size_t at = text.size();
            if (AddyUsageTable::HasDigit(s)) {
                text += AddyUsageTable::Numerals(s);
                inner.resize(text.size(), 0);
            } else for (size_t i = 0; i < s.size(); ++i) { text += s[i]; inner += (char)(word && i > 0); }
            if (text.size() > at) words.push_back({ at, text.size() - at, read.size(), reading.size(), lid });
            read += reading;
        }
        void Add(const UseText& t) {
            for (Piece p : t.words) { p.at += text.size(); p.readAt += read.size(); words.push_back(p); }
            text += t.text; read += t.read; inner += t.inner;
        }
        bool Known() const { for (const Piece& p : words) if (p.lid < 0) return false; return true; }
        void Words(std::vector<AddyRank::Word>& w, const DictionaryEngine& e) const {
            w.clear();
            for (const Piece& p : words) e.AddRankWord(w, std::wstring_view(read).substr(p.readAt, p.readLen), std::wstring_view(text).substr(p.at, p.len), (uint16_t)(p.lid < 0 ? 0 : p.lid));
        }
    };
    // How well the words of a text go together (nats). v1.2.11: by its words where they are known.
    double UseTogether(const UseText& t, AddyUsageTable::PairMemo* known = nullptr) const {
        if (!_mappedUse.HasWords()) return _mappedUse.Together(t.text);
        std::vector<uint64_t> u, more;
        std::vector<AddyRank::Word> w;
        std::vector<AddyRank::Unit> k;
        const auto add = [&](uint64_t h) { if (std::find(u.begin(), u.end(), h) == u.end()) u.push_back(h); };
        for (size_t i = 0; i < t.words.size();) {
            size_t e = i;
            const bool known1 = t.words[i].lid >= 0;
            while (e < t.words.size() && (t.words[e].lid >= 0) == known1) ++e;
            if (known1) {
                w.clear();
                for (size_t q = i; q < e; ++q) w.push_back({ {}, std::wstring_view(t.text).substr(t.words[q].at, t.words[q].len), (uint16_t)t.words[q].lid });
                AddyRank::Units(w, k);
                for (const auto& x : k) add(x.key);
            } else {
                more.clear();
                _mappedUse.WordsOf(std::wstring_view(t.text).substr(t.words[i].at, t.words[e - 1].at + t.words[e - 1].len - t.words[i].at), more);
                for (const uint64_t x : more) add(x);
            }
            i = e;
        }
        return _mappedUse.Together(u, known);
    }
    // v1.2.11 (rank1211): what the ranker adds to the model's cost of a rendering: its characters, its pairs of words, how many words it has and
    // the weights of its features. All words must be known.
    double RankCost(const UseText& t, bool begins = true) const {
        const auto& r = _mappedUse.Rank();
        std::vector<AddyRank::Word> w;
        std::vector<AddyRank::Unit> u;
        t.Words(w, *this);
        AddyRank::Units(w, u);
        _mappedUse.Classes(u);
        AddyUsageTable::WeightMemo known;
        if (_rankSolo) return SoloCost(w, u, t.text, known);
        const int cap = Tune(L"useCap", 100), capIn = Tune(L"useCapIn", 50);
        return _mappedUse.Cost(t.text, true, !_rankOpen, cap ? cap / 10.0 : 1e9, capIn ? capIn / 10.0 : cap ? cap / 10.0 : 1e9, t.inner) * 200.0 * r.capped - UseTogether(t) * r.pairs + r.word * (double)w.size() -
               r.theta * _mappedUse.Weight(w, u, begins, !_rankOpen, known);
    }
    // Two renderings of a part of a sentence, with the words around them: how much more x costs than y, without the model's own costs.
    // rx / ry = what their rare readings cost.
    bool RankOn() const { return _mappedUse.HasRanker() && Tune(L"rank1211", 0x7fffffff) != 0; }
    // Parallel place names (京都から大阪, 横浜より仙台) can otherwise be
    // confused with common nouns. Count only the short linking particles.
    static int PlaceLinks134(const UseText& text) {
        int links = 0;
        size_t end = std::wstring_view::npos;
        for (const auto& w : text.words) {
            if (w.lid < 1924 || w.lid > 1928 || w.len < 2) continue;
            if (end != std::wstring_view::npos && end < w.at && w.at - end <= 3) {
                const auto link = std::wstring_view(text.text).substr(end, w.at - end);
                if (link == L"から" || link == L"より" || link == L"と" || link == L"や" ||
                    link == L"か" || link == L"、" || link == L"からの" || link == L"と、" || link == L"や、") ++links;
            }
            end = w.at + w.len;
        }
        return links;
    }
    // The spelling model learned one word at a time. If the alternatives
    // disagree about the word boundaries (点滴|中 vs 点|的中), a common
    // written prefix does not tell us that the remaining Kanji have the
    // same reading. Leave these decisions to the word sequence model.
    static bool SameCuts134(const UseText& a, const UseText& b) {
        if (a.read.empty() || b.read.empty()) return true;
        if (a.read != b.read || a.words.size() != b.words.size()) return false;
        for (size_t i = 0; i < a.words.size(); ++i)
            if (a.words[i].readLen != b.words[i].readLen) return false;
        return true;
    }
    static bool SameCuts134(const StatLattice& lat, const StatLattice::RankedPath& a, const StatLattice::RankedPath& b) {
        if (a.nodes.size() != b.nodes.size()) return false;
        for (size_t i = 1; i < a.nodes.size(); ++i)
            if (lat.StartOf(a.nodes[i]) != lat.StartOf(b.nodes[i])) return false;
        return true;
    }
    double RankGap(const UseText& before, const UseText& x, const UseText& y, const UseText& after) const {
        UseText a = before, b = before;
        a.Add(x); a.Add(after);
        b.Add(y); b.Add(after);
        const LeftKnown* left = LeftWords();
        const bool begins = !left || left->begins;
        double gap = RankCost(a, begins) - RankCost(b, begins);
        const int places = PlaceLinks134(b) - PlaceLinks134(a);
        if (_context134.IsOpen() && (Tune(L"ctx134", 3) & 2) && a.text.size() >= 4 && b.text.size() >= 4 &&
            std::abs(gap) <= Tune(L"ctxGap134", 8500)) {
            const double confidence = SameCuts134(x, y) ? 1. : .01 * Tune(L"ctxSplit134", 65);
            if (confidence > 0.) {
                AddyContextModel::Sentence sentence(_context134, a.text, _contextWork134);
                gap += confidence * ContextBonus134(sentence, b.text);
            }
        }
        return gap + places * Tune(L"places134", 1600);
    }

    double ContextBonus134(AddyContextModel::Sentence& state, std::wstring_view other) const {
        using Sentence = AddyContextModel::Sentence;
        Sentence::Match match;
        bool both = false;
        const int prior = Tune(L"ctxPrior134", 14);
        const int mode = Tune(L"ctx135", 15);
        double evidence = state.Difference(other, Tune(L"ctxCount134", 1), &both,
                                           prior * .01f, Tune(L"ctxGuard134", 3), mode ? &match : nullptr);
        if (evidence == 0.) return 0.;
        int weight = both ? Tune(L"ctxKanji134", 710) : Tune(L"ctxKana134", 130);
        const double floor = .01 * Tune(L"ctxFloor134", 110);
        // v1.3.5. An ending alone (普通になる) or a short noun link
        // between frequent alternatives is weak evidence for a switch.
        const bool common = match.support >= Tune(L"ctxCommon135", 100) && match.peak >= Tune(L"ctxFrequent135", 1500);
        if ((mode & 1) && match.ending)
            weight = weight * Tune(L"ctxShort135", 18) / 100;
        else if ((mode & 2) && match.linked && common)
            weight = weight * Tune(L"ctxLink135", 25) / 100;
        else if (match.twoKanji && !match.ending && !match.calendar) {
            // Prefer context over marginal frequency for a complete
            // compound in a sentence, or for two uncommon words in a phrase.
            const bool sentence = match.context >= 8;
            const bool phrase = !sentence && match.peak < Tune(L"ctxRare135", 500) && (match.linked || match.context >= 4);
            if (((mode & 4) && sentence) || ((mode & 8) && phrase)) {
                weight = Tune(L"ctxDouble135", 1150);
                evidence -= prior * .01 * match.logPrior;
            }
        }
        const int cues = Tune(L"cues136", 3);
        if ((cues & 1) && both && !match.calendar && !match.ending && !match.linked &&
            match.context >= 5 && _cues136.IsOpen()) {
            AddySpellingCues::Match q;
            if (_cues136.Compare(state.Original(), other, q) && !q.adjacent &&
                q.first.size()==q.second.size()) {
                const double signal = q.Margin();
                const double floorCue = q.Compound() ? 1.25 : 2.5;
                const auto target = signal>0 ? q.second : q.first;
                const bool echo = q.left.find(target)!=q.left.npos || q.right.find(target)!=q.right.npos;
                const bool rare = signal>0 ? (q.frequency>500 && q.alternative<20) :
                                            (q.alternative>500 && q.frequency<20);
                // A lone glyph or an incidental repeated spelling is weak evidence.
                const int guard = Tune(L"guard136",7);
                const bool consistent = !(guard&1) || (signal*evidence>0. || std::abs(evidence)<.45);
                const bool enough = !(guard&2) || q.Content()>=2;
                const bool exceptional = (guard&4) && ((signal>0 && q.frequency>500 && q.frequency>6.*q.alternative) ||
                                         (signal<0 && q.alternative>500 && q.alternative>6.*q.frequency));
                if (std::abs(signal)>floorCue && consistent && enough && !echo &&
                    (!rare || std::abs(evidence)>3.) && (!exceptional || std::abs(evidence)>2.5)) {
                    const double gain = .01 * (q.Compound() ? Tune(L"cueDouble136", 145) : Tune(L"cueSingle136", 0));
                    evidence += gain * std::copysign(std::min(5., std::abs(signal)-floorCue), signal);
                }
            }
        }
        return weight * std::copysign(std::clamp(std::abs(evidence) - floor, 0., 12.), evidence);
    }
    // One clause typed on its own, nothing known around it, has weights of its own (AddyRank::Solo). soloRank, bits: 1 = the choice among the
    // model's renderings, 2 = Addy's own lattice, the model and MS-IME weighed against each other, 4 = the check of what the rules make of it.
    mutable bool _rankSolo = false; // the text that was decoded last is such a clause
    bool SoloOn(int bit) const { return RankOn() && _mappedUse.HasSolo() && (Tune(L"soloRank", 7) & bit) != 0; }
    double SoloCost(const std::vector<AddyRank::Word>& w, const std::vector<AddyRank::Unit>& u, const std::wstring& text, AddyUsageTable::WeightMemo& known) const {
        const auto& r = _mappedUse.Solo();
        const std::wstring shown = AddyUsageTable::Numerals(text);
        return (_mappedUse.Cost(shown, false, false) * r.capped + _mappedUse.Cost(shown, true, true) * r.marked) * 200.0 + r.word * (double)w.size() - r.theta * _mappedUse.Weight(w, u, true, true, known, true);
    }
    double RankRare() const { return _rankSolo ? _mappedUse.Solo().rare : _mappedUse.Rank().rare; }
    double RankTheta() const { return _rankSolo ? _mappedUse.Solo().theta : _mappedUse.Rank().theta; }
    bool LongWord(size_t kana) const { return kana >= (size_t)Tune(L"useInnerMin", 3); } // (から = 殻, やど = 宿: too short to tell)

    // v1.2.11 (left1211, bits; 0 = as v1.2.10): the words of the text before this one, where its reading is known and the model can write
    // it so. 1 = the new words are weighed together with them, as in one sentence; 2 = the first new word follows the last of them, not
    // the beginning of a sentence (会議|中, を|見る). nullptr = there is no such text, or its words are not known. They are read together
    // with the first Kana of what comes next (_leftNext): the と of 前払いと|言われた is another word than that of 箸と|皿.
    // 4 = a text that does not end like a sentence (typed clause by clause, or not typed to its end) is not taken for a whole one.
    struct LeftKnown { std::wstring text, reading, next; UseText words; uint16_t rid = 0; bool begins = true, ok = false; };
    mutable LeftKnown _left;
    mutable std::wstring _leftNext;
    mutable bool _rankOpen = false; // the sentence that was decoded last is one of 4
    bool RankOpen(const std::wstring& text) const {
        if (!(Tune(L"left1211", 3) & 4) || text.empty()) return false;
        return std::wstring_view(L"。！？!?…」）)").find(text.back()) == std::wstring_view::npos && !SentenceEnds(text);
    }
    const LeftKnown* LeftWords() const {
        if (leftPieces.empty() || !(Tune(L"left1211", 3) & 1) || UseLeft().empty() || !RankOn()) return nullptr;
        std::wstring text, read;
        for (const auto& p : leftPieces) { text += p.text; text += kPiece; read += p.reading; }
        if (_left.text != text || _left.reading != read || _left.next != _leftNext) {
            _left = LeftKnown();
            _left.text = text;
            _left.reading = read;
            _left.next = _leftNext;
            _left.begins = leftWhole;
            read += _leftNext;
            StatLattice lat;
            if (BuildStat(read, lat, true)) {
                _left.ok = true;
                size_t a = 0;
                for (const auto& p : leftPieces) {
                    const size_t b = a + p.reading.size();
                    std::wstring t = p.text;
                    StatResult path;
                    bool found = lat.ConstrainedCost(a, b, t, &path) < StatLattice::kInf;
                    if (!found && AddyUsageTable::HasDigit(t)) { // (Addy's own numerals: さんじ = 3時)
                        t = DigitsToKanjiNumerals(t);
                        found = lat.ConstrainedCost(a, b, t, &path) < StatLattice::kInf;
                    }
                    const UseText u = found ? RegionText(read, path.words, a, b, t) : UseText();
                    if (!found || u.words.empty() || !u.Known()) { _left.ok = false; break; }
                    _left.words.Add(u);
                    for (const auto& w : path.words) if (w.end == b) _left.rid = w.rid;
                    a = b;
                }
            }
        }
        return _left.ok ? &_left : nullptr;
    }
    // May the ranker judge words of this text? Not when something stands before it whose words are not known.
    bool LeftClear() const { return UseLeft().empty() || LeftWords(); }

    // How unusual the usage table finds a sentence, in the model's cost units (-500 ln P): what follows what (useWeight
    // percent), less how well its words go together anywhere in the sentence (useTogether percent).
    double UsageCost(const UseText& t, bool capped = true) const {
        const int together = Tune(L"useTogether", _mappedUse.HasWords() ? 60 : 30), cap = capped ? Tune(L"useCap", 100) : 0, capIn = capped ? Tune(L"useCapIn", 50) : 0;
        return _mappedUse.Cost(t.text, true, true, cap ? cap / 10.0 : 1e9, capIn ? capIn / 10.0 : cap ? cap / 10.0 : 1e9, t.inner) * 5.0 * Tune(L"useWeight", 40) -
               (together ? UseTogether(t) * 5.0 * together : 0.0);
    }
    // Both at once: with the ceilings and without them. (`row`: the characters' costs, kept from one rendering to the next.)
    void UsageCosts(const UseText& t, AddyUsageTable::Row& row, double& capped, double& full) const {
        const int together = Tune(L"useTogether", _mappedUse.HasWords() ? 60 : 30), cap = Tune(L"useCap", 100), capIn = Tune(L"useCapIn", 50);
        const double most = cap ? cap / 10.0 : 1e9, mostIn = capIn ? capIn / 10.0 : most;
        _mappedUse.Costs(t.text, row);
        double a = 0.0, b = 0.0;
        for (size_t i = 1; i < row.c.size(); ++i) {
            const double c = row.c[i];
            a += std::min(c, i <= t.inner.size() && t.inner[i - 1] ? mostIn : most);
            b += c;
        }
        const double pairs = together ? UseTogether(t) * 5.0 * together : 0.0;
        capped = a * 5.0 * Tune(L"useWeight", 40) - pairs;
        full = b * 5.0 * Tune(L"useWeight", 40) - pairs;
    }
    double UsageCost(const UseText& before, const UseText& mid, const UseText& after, bool capped) const {
        UseText t = before;
        t.Add(mid);
        t.Add(after);
        return UsageCost(t, capped);
    }
    // The texts show spellings, not readings: that 塩, 弦 or 昨夜 is a common word speaks for しお, げん, さくや, not for えん,
    // つる, ゆうべ. So a word read in a way that is rare for its spelling pays a part of -500 ln P(reading | spelling) (useRare
    // percent; soloRare for a clause on its own). Not suffixes, prefixes and numerals (四|月, 一日|中, 期日|前): what stands
    // beside them decides how they are read, and that the table sees. use1210 bit 64.
    int RareWord(uint16_t lid, std::wstring_view reading, std::wstring_view surface) const {
        if (reading.substr(0, 3) == L"こまか" && !surface.empty() && surface[0] == L'細') { // 細かかった, not 細かった (that is ほそかった)
            size_t n = 1;
            while (n < surface.size() && surface[n] >= 0x3041 && surface[n] <= 0x3096) ++n;
            if (n == 1 || reading.substr(2, n - 1) != surface.substr(1, n - 1)) return 30000;
        }
        switch (_mappedStat.GroupOf(lid)) {
            case MappedStatDict::G_NOUN: case MappedStatDict::G_SAHEN: case MappedStatDict::G_NA_ADJ: case MappedStatDict::G_ADV_NOUN:
            case MappedStatDict::G_PRONOUN: case MappedStatDict::G_PROPER: case MappedStatDict::G_VERB: case MappedStatDict::G_ADJ:
            case MappedStatDict::G_ADVERB: return _mappedUse.Rare(surface, reading);
        }
        return 0;
    }
    // ... for two renderings of reading [a, b): how much more the first one pays.
    double RareCost(const std::wstring& reading, const std::vector<StatWord>& x, const std::vector<StatWord>& y, size_t a, size_t b) const {
        if (!(Tune(L"use1210", 0x7fffffff) & 64) || x.empty() || y.empty()) return 0.0;
        int diff = 0;
        for (const auto& w : x) if (w.start >= a && w.end <= b) diff += RareWord(w.lid, std::wstring_view(reading).substr(w.start, w.end - w.start), w.surface);
        for (const auto& w : y) if (w.start >= a && w.end <= b) diff -= RareWord(w.lid, std::wstring_view(reading).substr(w.start, w.end - w.start), w.surface);
        return diff * Tune(L"useRare", 20) / 100.0;
    }
    // The same word boundaries in reading [a, b)?
    static bool SameCuts(const std::vector<StatWord>& x, const std::vector<StatWord>& y, size_t a, size_t b) {
        std::vector<size_t> cx, cy;
        for (const auto& w : x) if (w.start >= a && w.end <= b) cx.push_back(w.end);
        for (const auto& w : y) if (w.start >= a && w.end <= b) cy.push_back(w.end);
        return !cx.empty() && cx == cy;
    }
    // The rendering `text` of reading [a, b), with the word boundaries of `words` where they spell it.
    UseText RegionText(const std::wstring& reading, const std::vector<StatWord>& words, size_t a, size_t b, const std::wstring& text) const {
        UseText t;
        for (const auto& w : words) if (w.start >= a && w.end <= b) t.Add(w.surface, LongWord(w.end - w.start), w.lid, std::wstring_view(reading).substr(w.start, w.end - w.start));
        if (t.text != (AddyUsageTable::HasDigit(text) ? AddyUsageTable::Numerals(text) : text)) { t = UseText(); t.Add(text); }
        return t;
    }

    static bool HasKanji(std::wstring_view s) {
        for (const wchar_t c : s) if (c >= 0x4E00 && c <= 0x9FFF) return true;
        return false;
    }
    // How many verbs of reading [a, b) are in Kana in `x` and have a Kanji in `y`.
    int KanaVerbs(const std::vector<StatWord>& x, const std::vector<StatWord>& y, size_t a, size_t b) const {
        int n = 0;
        for (const auto& v : y) {
            if (v.start < a || v.end > b || _mappedStat.GroupOf(v.lid) != MappedStatDict::G_VERB || !HasKanji(v.surface)) continue;
            bool kana = true;
            for (const auto& w : x) if (w.start < v.end && w.end > v.start && HasKanji(w.surface)) kana = false;
            n += kana;
        }
        return n;
    }
    static std::vector<StatWord> PathForm(const StatLattice& lat, const StatLattice::RankedPath& p) {
        std::vector<StatWord> v;
        size_t at = 0;
        lat.EachWord(p, [&](int, std::wstring_view r, std::wstring_view s, uint16_t lid, uint16_t rid) {
            StatWord w{};
            w.start = at; w.end = at += r.size(); w.surface = std::wstring(s); w.lid = lid; w.rid = rid;
            v.push_back(std::move(w));
        });
        return v;
    }

    // v1.2.11: for the tools that fit the ranker (nbest12): every rendering RankByUsage looks at, with the parts of its score and its features.
    struct RankProbe { std::wstring text; double cost, chars, rare, own, pairs, words; std::vector<uint64_t> features; bool solo = false; double total = 0; std::vector<std::pair<std::wstring, uint16_t>> spelled; std::vector<std::wstring> read; std::vector<std::vector<uint8_t>> classes; }; // (solo: pairs = the characters' cost as a whole sentence)
    std::vector<RankProbe>* rankProbe = nullptr;
    static void ProbeWords(RankProbe& p, const std::vector<AddyRank::Word>& words, const std::vector<AddyRank::Unit>& units, double total) { // v1.3.1: ... and its words
        p.total = total;
        p.classes.resize(words.size());
        for (const auto& w : words) { p.spelled.push_back({ std::wstring(w.surface), w.lid }); p.read.push_back(std::wstring(w.reading)); }
        for (const auto& u : units) p.classes[(size_t)u.word].assign(u.cls, u.cls + u.classes);
    }

    // v1.2.10 (use1210 bit 1): the model ranks the renderings of a sentence by word frequency and parts of speech; among
    // those it finds nearly as good, take the one everyday text would write.
    // v1.2.11 (spell1211): words written in a way that is right but not the usual one (友だち, the noun 受け付け). The texts have both ways,
    // so the fitted weights leave it open. Result: how many of them stand in `words` from `from` on.
    int Unusual1211(const std::vector<AddyRank::Word>& words, size_t from) const {
        int n = 0;
        for (size_t i = from; i < words.size(); ++i)
            n += words[i].surface == L"友だち" || (words[i].surface == L"受け付け" && _mappedStat.GroupOf(words[i].lid) != MappedStatDict::G_VERB) ? 1
               : words[i].surface == L"等" && words[i].reading == L"など" ? 2 : 0; // 日本など, not 日本等
        return n;
    }
    // v1.3.1 (swap131): a content word with a Kanji or in Katakana, no proper noun
    bool MaySwap131(uint16_t lid, std::wstring_view s) const {
        switch (_mappedStat.GroupOf(lid)) {
            case MappedStatDict::G_NOUN: case MappedStatDict::G_SAHEN: case MappedStatDict::G_NA_ADJ: case MappedStatDict::G_ADV_NOUN:
            case MappedStatDict::G_VERB: case MappedStatDict::G_ADJ: case MappedStatDict::G_NOUN_SUFFIX: case MappedStatDict::G_ADVERB: break;
            default: return false;
        }
        for (wchar_t c : s) if (StatLattice::IsKanji(c) || StatLattice::IsKatakana(c)) return true;
        return false;
    }
    void RankByUsage(const StatLattice& lat, StatResult& out, bool follows = false) const {
        const int bits = Tune(L"use1210", 0x7fffffff);
        if (!_mappedUse.IsOpen() || !(bits & 1) || (out.segments.size() < 2 && UseLeft().empty() && !(bits & 32))) return;
        for (const auto& sg : out.segments) if (sg.hasUserWord) return; // the user's own words stay
        std::vector<StatLattice::RankedPath> paths;
        lat.Ranked((size_t)Tune(L"usePaths", 80), Tune(L"useMargin", 5500), paths); // (v1.3.1: 40 and 4000 until v1.3.0)
        size_t best = 0;
        double bestCost = 0.0;
        const std::wstring left(UseLeft());
        // One clause on its own, nothing known around it: no sentence marks, a lower weight, and a whole dictionary word
        // (肉屋, 徳島市, 高知城) before the same reading put together from pieces (肉や, 得しまし, 高地上), the more so
        // the longer it is.
        bool alone = left.empty() && out.segments.size() < 2;
        bool suffix = false; // 日本|側, 日本|史, 家庭|系: the clause is noun + suffix, which the model cuts in two
        if (left.empty() && out.segments.size() == 2 && out.segments[1].wordCount == 1 && out.segments[1].firstWord < out.words.size() &&
            _mappedStat.GroupOf(out.words[out.segments[1].firstWord].lid) == MappedStatDict::G_NOUN_SUFFIX) alone = suffix = true;
        for (size_t i = 0; left.empty() && !alone && i < paths.size(); ++i) alone = paths[i].nodes.size() == 1;
        const std::vector<StatWord> bestForm = paths.empty() ? std::vector<StatWord>() : PathForm(lat, paths[0]);
        const int forms = Tune(L"useVerbForm", 7);
        const bool bestVerb = !bestForm.empty() && (forms & (_mappedStat.GroupOf(bestForm[0].lid) == MappedStatDict::G_ADJ ? 2 : 1)) && VerbForm1210(bestForm);
        if (left.empty() && bestVerb && (forms & 4)) alone = true; // (見なくても|いい, 着|始めた)
        const int soloWeight = suffix ? Tune(L"soloSuffix", 20) : Tune(L"soloWeight", 20);
        const int soloWhole = Tune(L"soloWhole", 300) + Tune(L"soloWholeKana", 400) * std::max(0, (out.segments.empty() ? 0 : (int)out.segments.back().end) - 2);
        // A new word of Addy's own list (アオハル, マタハラ, 置き配) is rare in the texts: a sentence without it has to be clearly
        // better (useKeep; the texts hold hardly any Latin letters, so a Latin name loses to its Katakana only at three times that).
        const int keep = Tune(L"useKeep", 6000);
        std::vector<std::wstring> own;
        if (keep && !paths.empty()) {
            for (auto& w : lat.PathWords(paths[0])) {
                const auto* te = AddyTrending::Find(w.first);
                if (te && !te->ambiguous && w.second == te->primary) own.push_back(std::move(w.second));
            }
        }
        // Among the paths with the same word boundaries the full usage cost decides, then between those winners the capped one.
        struct Group { std::vector<size_t> cuts; size_t path = 0; double full = 0.0, capped = 0.0; };
        std::vector<Group> groups;
        const bool ranked = !alone && (RankOn() || rankProbe); // v1.2.11
        const bool solo = alone && (rankProbe || (SoloOn(1))); // ... the clause on its own, with its own weights
        const bool byCuts = !alone && !ranked && Tune(L"useGroups", 1) != 0;
        std::vector<std::pair<std::wstring, std::wstring>> bestWords;
        const bool onlyBest = Tune(L"useInnerBest", 1) != 0;
        if (onlyBest && !paths.empty()) bestWords = lat.PathWords(paths[0]);
        AddyUsageTable::Row row;
        const int rareWeight = bits & 64 ? Tune(alone ? L"soloRare" : L"useRare", 20) : 0;
        std::unordered_map<int, int> rareOf; // by node
        std::vector<AddyRank::Word> rankWords;
        std::vector<AddyRank::Unit> rankUnits;
        std::vector<uint64_t> leftUnits, allUnits;
        std::unique_ptr<AddyUsageTable::WeightMemo> weightMemo;
        std::unique_ptr<AddyUsageTable::PairMemo> pairMemo;
        const LeftKnown* leftKnown = nullptr; // v1.2.11
        const bool open = ranked && !paths.empty() && RankOpen(left + paths[0].text);
        if (follows) { _rankOpen = open; _rankSolo = alone && SoloOn(2); }
        if (solo) weightMemo = std::make_unique<AddyUsageTable::WeightMemo>();
        if (ranked) {
            weightMemo = std::make_unique<AddyUsageTable::WeightMemo>();
            pairMemo = std::make_unique<AddyUsageTable::PairMemo>();
            leftKnown = left.empty() ? nullptr : LeftWords();
            if (!leftKnown) _mappedUse.WordsOf(left, leftUnits);
        }
        // A verb or an adjective that the model finds most probable, typed alone (useVerbForm: 1 = verbs, 2 = adjectives, 4 = also one that
        // makes two clauses with its auxiliaries): only another form like it may take its place (死にたい, not 死に体; 太いね, not 太い根), and the same
        // verb in Kana (うらなくても) has to be clearly more usual than its Kanji (useVerbKana). The table counts letters, not words.
        const bool verbAlone = alone && bestVerb;
        const int renyou = alone ? Tune(L"soloRenyou", 400) : 0;
        const int verbKana = verbAlone ? Tune(L"useVerbKana", 1000) : 0;
        const int spell = Tune(L"spell1211", 1500); // v1.2.11
        const int swapRounds = Tune(L"swap131", 2), swapMargin = Tune(L"swapMargin131", 12000), swapEach = Tune(L"swapEach131", 8); // v1.3.1
        const int whole131 = Tune(L"whole131", 6000); // v1.3.1: a word of the lists typed alone, and within a sentence
        const int term131 = Tune(L"term131", 3000); const int clause131 = Tune(L"clause131", 4500);
        const int known131 = Tune(L"known131", 2000);
            // v1.3.1: with more candidates than the weights were learned with, the learned weights count for less and the characters for more (%; 100 = v1.3.0); v1.3.2: 85 instead of 70, the new weights were learned with that many candidates
            const double theta131 = Tune(L"theta131", 85) / 100.0, chars131 = Tune(L"chars131", 110) / 100.0;
            const int like131 = Tune(L"like131", 30), rival131 = Tune(L"rival131", 0); // the part of it (%) that a word gets that is read like an ordinary phrase / word
            const auto less131 = [&](int like, int bit) { return std::min((like & bit) ? like131 : 100, (like & 4) ? rival131 : 100); };
        const bool text131 = Tune(L"text131", 1) != 0; // ... whichever way the text is cut into words
        std::unordered_map<int, int> sureOf, listedOf; // by node
        int swaps = 0;
        size_t swapped = (size_t)-1;
        // Score only the actual conversion, not the many isolated lookups
        // used to fill menus, test segment boundaries or generate predictions.
        const bool contextual = follows && ranked && _context134.IsOpen() && (Tune(L"ctx134", 3) & 1);
        std::vector<double> costs;
        if (contextual) costs.reserve(paths.size() + 32);
        for (size_t i = 0; i < paths.size(); ++i) {
            double lost = 0.0;
            if (i && alone && !solo) {
                const std::vector<StatWord> form = PathForm(lat, paths[i]);
                if (verbAlone && !VerbForm1210(form)) continue;
                // 鳥です, 店かな: the stem of a verb (取り, 見せ) with です or かな behind it is no phrase
                if (renyou && form.size() >= 2 && _mappedStat.GroupOf(form[0].lid) == MappedStatDict::G_VERB && StatLattice::RenyouVerb(form[0].lid) &&
                    (form[1].surface == L"です" || form[1].surface == L"でし" || form[1].surface == L"かな" || form[1].surface == L"だ" || form[1].surface == L"だっ")) lost += renyou;
                if (verbKana) lost += verbKana * KanaVerbs(form, bestForm, 0, (size_t)-1);
            }
            for (const auto& w : own) if (paths[i].text.find(w) == std::wstring::npos) lost += StatLattice::IsAsciiAlpha(w[0]) ? keep * 3 : keep;
            const double lostOwn = lost;
            if (rareWeight) lat.EachWord(paths[i], [&](int node, std::wstring_view r, std::wstring_view s, uint16_t lid, uint16_t) {
                const auto f = rareOf.emplace(node, 0);
                if (f.second) f.first->second = RareWord(lid, r, s);
                lost += f.first->second * rareWeight / 100.0;
            });
            Group g;
            g.path = i;
            if (solo) {
                const auto& r = _mappedUse.Solo();
                rankWords.clear();
                lat.EachWord(paths[i], [&](int, std::wstring_view rd, std::wstring_view s, uint16_t lid, uint16_t) { AddRankWord(rankWords, rd, s, lid); });
                AddyRank::Units(rankWords, rankUnits);
                _mappedUse.Classes(rankUnits);
                g.full = g.capped = paths[i].cost + (lost - lostOwn) * r.rare + lostOwn * r.own + SoloCost(rankWords, rankUnits, paths[i].text, *weightMemo) + spell * Unusual1211(rankWords, 0);
                // v1.3.1 (whole131): the name of a person or a work typed alone (大杉漣, not 多すぎれん; 三連発): the texts hardly ever end in a name
                if (text131) lat.EachListed(paths[i], [&](int node, std::wstring_view rd, std::wstring_view s) { if (Sure131(rd, s) == 1) g.full = g.capped = g.capped - (s.size() == paths[i].text.size() ? whole131 : clause131) * less131(lat.LikePhrase(node), 2) / 100; });
                else if (const int more = paths[i].nodes.size() == 1 ? whole131 : clause131) lat.EachWord(paths[i], [&](int node, std::wstring_view rd, std::wstring_view s, uint16_t, uint16_t) { if (Sure131(rd, s) == 1) g.full = g.capped = g.capped - more * less131(lat.LikePhrase(node), 2) / 100; });
                if (rankProbe) {
                    const std::wstring shown = AddyUsageTable::Numerals(paths[i].text);
                    const double chars = _mappedUse.Cost(shown, false, false) * 200.0, marked = _mappedUse.Cost(shown, true, true) * 200.0;
                    rankProbe->push_back({ paths[i].text, (double)(paths[i].cost - paths[0].cost), chars, lost - lostOwn, lostOwn, marked, (double)rankWords.size(), {}, true });
                    AddyRank::Features(rankWords, rankUnits, true, true, _mappedUse.Rank().classBits, [&](uint64_t h) { rankProbe->back().features.push_back(AddyRank::Solo(h)); });
                    ProbeWords(rankProbe->back(), rankWords, rankUnits, g.capped);
                }
            } else if (alone) {
                const std::wstring shown = AddyUsageTable::Numerals(paths[i].text);
                double use = _mappedUse.Cost(shown, false, false);
                // (今日ですか, not 教ですか: one Kanji in the place of a longer word is counted from 教える, 教室 ... - how often a text begins with it says more.)
                if (paths[i].nodes.size() >= 2 && bestForm[0].surface.size() >= 2 && HasKanji(bestForm[0].surface)) {
                    const std::vector<StatWord> form = PathForm(lat, paths[i]);
                    if (form[0].end == bestForm[0].end && form[0].surface.size() == 1 && HasKanji(form[0].surface)) use = std::max(use, _mappedUse.Cost(shown, true, false));
                }
                // One Kanji read with three or more Kana (既 = すんで, 性 = さが, 献 = みつぐ): the texts count the character in whatever
                // word it stands in, so that it is a common one says nothing about this reading.
                if (paths[i].nodes.size() == 1 && paths[i].text.size() == 1 && paths[i].text[0] >= 0x4E00 && paths[i].text[0] <= 0x9FFF && out.segments.back().end >= 3)
                    use = std::max(use, Tune(L"soloOneMin", 1100) / 100.0);
                g.full = g.capped = paths[i].cost + lost + use * 5.0 * soloWeight - (paths[i].nodes.size() == 1 ? soloWhole : 0);
            } else if (ranked) {
                // v1.2.11: everything at once, each with the weight that was fitted for it (RankModel.h)
                const auto& r = _mappedUse.Rank();
                UseText use;
                rankWords.clear();
                if (leftKnown) { use = leftKnown->words; leftKnown->words.Words(rankWords, *this); }
                else use.Add(left);
                const size_t before = rankWords.size();
                double sure = 0.0;
                lat.EachWord(paths[i], [&](int node, std::wstring_view rd, std::wstring_view s, uint16_t lid, uint16_t) {
                    use.Add(s, LongWord(rd.size()) && (!onlyBest || std::find(bestWords.begin(), bestWords.end(), std::pair<std::wstring, std::wstring>(rd, s)) != bestWords.end()), lid);
                    AddRankWord(rankWords, rd, s, lid);
                    if (term131 || known131) {
                        const auto f = sureOf.try_emplace(node, 0);
                        if (f.second) { const int kind = Sure131(rd, s); f.first->second = kind == 1 ? (text131 ? 0 : term131 * less131(lat.LikePhrase(node), 1) / 100) : kind == 2 ? known131 : 0; }
                        sure += f.first->second;
                    }
                });
                if (text131 && term131) lat.EachListed(paths[i], [&](int node, std::wstring_view rd, std::wstring_view s) {
                    const auto f = listedOf.try_emplace(node, 0);
                    if (f.second && Sure131(rd, s) == 1) f.first->second = term131 * less131(lat.LikePhrase(node), 1) / 100;
                    sure += f.first->second;
                });
                const int cap = Tune(L"useCap", 100), capIn = Tune(L"useCapIn", 50);
                const double most = cap ? cap / 10.0 : 1e9, mostIn = capIn ? capIn / 10.0 : most;
                _mappedUse.Costs(use.text, row);
                double chars = 0.0;
                for (size_t c = 1; c + (open ? 1 : 0) < row.c.size(); ++c) chars += std::min(row.c[c], c <= use.inner.size() && use.inner[c - 1] ? mostIn : most);
                AddyRank::Units(rankWords, rankUnits);
                _mappedUse.Classes(rankUnits);
                allUnits = leftUnits;
                for (const auto& u : rankUnits) if (std::find(leftUnits.begin(), leftUnits.end(), u.key) == leftUnits.end()) allUnits.push_back(u.key);
                const double pairs = _mappedUse.Together(allUnits, pairMemo.get());
                g.full = g.capped = paths[i].cost + (lost - lostOwn) * r.rare + lostOwn * r.own + chars * 200.0 * r.capped * chars131 - pairs * r.pairs +
                                    r.word * (double)(rankWords.size() - before) - r.theta * theta131 * _mappedUse.Weight(rankWords, rankUnits, leftKnown ? leftKnown->begins : left.empty(), !open, *weightMemo) + spell * Unusual1211(rankWords, before) - sure
                                    - PlaceLinks134(use) * Tune(L"places134", 1600);
                if (rankProbe) {
                    rankProbe->push_back({ paths[i].text, (double)(paths[i].cost - paths[0].cost), chars * 200.0, lost - lostOwn, lostOwn, pairs, (double)rankWords.size(), {} });
                    AddyRank::Features(rankWords, rankUnits, leftKnown ? leftKnown->begins : left.empty(), !open, _mappedUse.Rank().classBits, [&](uint64_t h) { rankProbe->back().features.push_back(h); });
                    ProbeWords(rankProbe->back(), rankWords, rankUnits, g.capped);
                }
            } else {
                UseText use;
                use.Add(left);
                size_t at = 0;
                lat.EachWord(paths[i], [&](int, std::wstring_view rd, std::wstring_view s, uint16_t lid, uint16_t) {
                    use.Add(s, LongWord(rd.size()) && (!onlyBest || std::find(bestWords.begin(), bestWords.end(), std::pair<std::wstring, std::wstring>(rd, s)) != bestWords.end()), lid, rd);
                    if (byCuts) g.cuts.push_back(at += rd.size());
                });
                UsageCosts(use, row, g.capped, g.full);
                g.capped += paths[i].cost + lost;
                g.full = byCuts ? g.full + (paths[i].cost + lost) : g.capped;
            }
            if (contextual) costs.push_back(g.capped);
            size_t k = 0;
            while (k < groups.size() && groups[k].cuts != g.cuts) ++k;
            if (k == groups.size()) groups.push_back(std::move(g));
            else if (g.full < groups[k].full) groups[k] = std::move(g);
            // v1.3.1: the best sentence so far with one word changed for a rarer one of the same reading, and once more from the new best
            if (i + 1 == paths.size() && ranked && swaps < swapRounds && groups[0].path != swapped) {
                ++swaps;
                swapped = groups[0].path;
                const StatLattice::RankedPath from = paths[swapped];
                lat.Swaps(from, swapMargin, (size_t)swapEach, [&](uint16_t lid, std::wstring_view, std::wstring_view s) { return MaySwap131(lid, s); }, paths);
            }
        }
        for (const Group& g : groups) if (&g == &groups[0] || g.capped < bestCost) { best = g.path; bestCost = g.capped; }
        if (contextual && costs.size() == paths.size() && paths.size() >= 2) {
            const size_t initial = best;
            const double limit = bestCost + Tune(L"ctxMargin134", 5000);
            const std::wstring base = AddyUsageTable::Numerals(left + paths[initial].text);
            if (base.size() >= 4 && base.size() <= 96) {
                AddyContextModel::Sentence state(_context134, base, _contextWork134);
                for (size_t i = 0; i < paths.size(); ++i) {
                    if (i == initial || costs[i] > limit) continue;
                    const double confidence = SameCuts134(lat, paths[initial], paths[i]) ? 1. : .01 * Tune(L"ctxSplit134", 65);
                    if (confidence <= 0.) continue;
                    const auto alt = AddyUsageTable::Numerals(left + paths[i].text);
                    if (alt.size() < 4) continue;
                    const double cost = costs[i] - confidence * ContextBonus134(state, alt);
                    if (cost < bestCost) { best = i; bestCost = cost; }
                }
            }
        }
        if (best) lat.Take(paths[best], out);
    }

    // Does `text`, a rendering of reading [a, b), hold a name of the net dictionary (ヒカキン, ヨルシカ, 渋谷ハル, 森カリオペ)? The example
    // texts hardly know such names: what the usage table says for `other` then means nothing (useNetMin: Kana, 0 = off).
    // (A name in plain Hiragana, らっだぁ, counts only against other Kana, ラッだぁ: ととのった is no name but 整った.)
    bool NetNameIn(const std::wstring& reading, size_t a, size_t b, const std::wstring& text, const std::wstring& other) const {
        const size_t least = (size_t)Tune(L"useNetMin", 4);
        if (least == 0 || !_mappedNet.IsOpen()) return false;
        bool kanji = false;
        for (wchar_t c : other) kanji |= c >= 0x4E00 && c <= 0x9FFF;
        std::wstring s;
        for (size_t i = a; i + least <= b; ++i) {
            for (size_t len = std::min<size_t>(20, b - i); len >= least; --len) {
                const std::wstring_view r(reading.data() + i, len);
                s.clear();
                if (_mappedNet.LookupTop(r, s) && (s != r || !kanji) && text.find(s) != std::wstring::npos && other.find(s) == std::wstring::npos) return true;
            }
        }
        return false;
    }

    // v1.2.11: ... but beyond netRank the ranker's opinion counts even so (換気扇のスイッチ, not 換気扇のSwitch; 0 = never).
    // Is `text` a Latin name, or the first word for `reading` in Addy's lists of net words? The model and the texts know little about those.
    bool OfNetLists(const std::wstring& reading, const std::wstring& text) const {
        for (const wchar_t c : text) if (StatLattice::IsAsciiAlpha(c)) return true;
        if (const auto* te = AddyTrending::Find(reading)) if (text == te->primary) return true;
        std::wstring first;
        return _mappedNet.IsOpen() && _mappedNet.LookupTop(reading, first) && first == text;
    }
    double NetNameUse1211(double use) const {
        const double most = Tune(L"netRank", 0);
        return most <= 0 || std::fabs(use) <= most ? 0.0 : use > 0 ? use - most : use + most;
    }

    // The words of `stat` outside reading [a, b): the text before and after a region.
    void TextAround(const std::wstring& reading, const StatResult& stat, size_t a, size_t b, UseText& before, UseText& after) const {
        if (const LeftKnown* l = LeftWords()) before = l->words;
        else before.Add(UseLeft());
        for (const auto& w : stat.words) {
            if (w.end <= a) before.Add(w.surface, LongWord(w.end - w.start), w.lid, std::wstring_view(reading).substr(w.start, w.end - w.start));
            else if (w.start >= b) after.Add(w.surface, LongWord(w.end - w.start), w.lid, std::wstring_view(reading).substr(w.start, w.end - w.start));
        }
    }

    // MS-IME 併用: reconcile MS-IME's clause list with the statistical engine's path. The reading is cut into
    // regions at positions where both agree on a word boundary; inside a region whose two renderings differ,
    // the model scores MS-IME's rendering (ConstrainedCost) and replaces it when it is clearly worse.
    //   `threshold` = minimum cost margin for the model to win (MS-IME and Addy's own lattice have their own).
    void ArbitrateMsWithStat(const std::wstring& reading, std::vector<std::wstring>& msClauses,
                             std::vector<std::wstring>& msSurf, const StatResult& stat, const StatLattice& lat,
                             int threshold, bool weakSpotFilters, bool overrideUnreachable,
                             const std::vector<char>* locked = nullptr, const std::vector<char>* curated = nullptr,
                             std::vector<char>* replacedOut = nullptr, const std::vector<char>* kanaCurated = nullptr) {
        if (statArbLogOn) statArbLog.clear();
        const size_t n = reading.size();
        if (replacedOut) replacedOut->assign(n + 1, 0);
        if (msClauses.size() != msSurf.size() || stat.words.empty()) return;
        std::vector<char> msCut(n + 1, 0), wordCut(n + 1, 0), segCut(n + 1, 0);
        size_t p = 0;
        msCut[0] = 1;
        for (const auto& c : msClauses) { p += c.size(); if (p > n) return; msCut[p] = 1; }
        if (p != n) return;
        for (const auto& w : stat.words) { if (w.end > n) return; wordCut[w.start] = 1; wordCut[w.end] = 1; }
        for (const auto& s : stat.segments) { if (s.end > n) return; segCut[s.start] = 1; segCut[s.end] = 1; }

        std::vector<std::wstring> outClauses, outSurf;
        size_t ci = 0, wi = 0, a = 0;
        bool changed = false;
        while (a < n) {
            size_t b = a + 1;
            while (b < n && !(msCut[b] && wordCut[b])) ++b;
            const size_t ciStart = ci, wiStart = wi;
            std::wstring M, S;
            bool mKnown = true;
            for (size_t pos = a; ci < msClauses.size() && pos < b; ++ci) {
                if (msSurf[ci].empty()) mKnown = false; else M += msSurf[ci];
                pos += msClauses[ci].size();
            }
            for (; wi < stat.words.size() && stat.words[wi].end <= b; ++wi) S += stat.words[wi].surface;

            bool useStat = false;
            int margin = 0;
            int logUse = 0, logDiff = 0, logNeed = 0; // v1.2.10, for the log only
            // How the two renderings differ, as the model sees it:
            //   'X' different word boundaries (運動か|伊野尾|弁当 vs 運動会|の|お弁当) - a structural disagreement
            //   'H' the same boundaries, another part of speech somewhere (道|だった vs どう|だった)
            //   'P' the same boundaries and parts of speech (引く vs 弾く): the margin is the bare word-frequency prior
            char kind = 'X';
            if (!mKnown) {
                useStat = statTuning.hintWhenMsUnknown;
                margin = -2;
            } else if (M != S) {
                StatResult basePath;
                int cc = lat.ConstrainedCost(a, b, M, &basePath);
                bool digitMisread = false;
                if (cc >= StatLattice::kInf && statTuning.keepBaseDigits && Tune(L"digitRecheck", 1)) {
                    // v1.2.3: the base wrote Arabic digits (the model has no digit tokens, so that counts as
                    // unreachable) where the model reads no number at all (読み進めるの2時間がかかった /
                    // 読み進めるのに時間がかかった): score the base with Kanji numerals instead.
                    auto isD = [](wchar_t c) { return (c >= L'0' && c <= L'9') || (c >= 0xFF10 && c <= 0xFF19); };
                    bool dM = false, numS = false;
                    for (wchar_t c : M) if (isD(c)) { dM = true; break; }
                    for (wchar_t c : S) if (isD(c) || std::wstring_view(L"〇一二三四五六七八九十百千").find(c) != std::wstring_view::npos) { numS = true; break; }
                    // v1.2.7 (num127): also when the model reads a number there too, as long as the two differ in
                    // more than the numerals' notation (1時間や済ませる / 一時間休ませる, もうさん10分 / もう三十分).
                    const bool num127 = dM && numS && Tune(L"num127", 1) != 0 && DigitsToKanjiNumerals(M) != S;
                    if ((dM && !numS) || num127) {
                        const std::wstring M2 = DigitsToKanjiNumerals(M);
                        basePath = StatResult();
                        const int cc2 = lat.ConstrainedCost(a, b, M2, &basePath);
                        if (cc2 < StatLattice::kInf) { cc = cc2; digitMisread = true; }
                    }
                }
                if (cc >= StatLattice::kInf) { margin = -1; useStat = overrideUnreachable; }
                else {
                    margin = cc - lat.BestCost();
                    if (UseOn(locked ? 2 : 4, stat.segments.size(), msClauses.size())) {
                        // v1.2.10: ... against the sentence chosen with the usage table, and with its opinion of the two
                        // (0 = no worse than the model's text; -1 is taken: not in the lattice).
                        UseText before, after, m, s;
                        TextAround(reading, stat, a, b, before, after);
                        const int cs = lat.ConstrainedCost(a, b, S);
                        if (Tune(L"useInnerArb", 3) & 1) { m = RegionText(reading, basePath.words, a, b, M); s = RegionText(reading, stat.words, a, b, S); }
                        else { m.Add(M); s.Add(S); }
                        const bool capped = !Tune(L"useGroups", 1) || !SameCuts(basePath.words, stat.words, a, b);
                        // v1.2.11: by the ranker where the words of both sides are known
                        const bool byRank = RankOn() && (Tune(L"rankArb", 3) & 1) && LeftClear() && m.Known() && s.Known() && before.Known() && after.Known();
                        double use = byRank ? RankGap(before, m, s, after) + RareCost(reading, basePath.words, stat.words, a, b) * RankRare()
                                            : UsageCost(before, m, after, capped) - UsageCost(before, s, after, capped) + RareCost(reading, basePath.words, stat.words, a, b);
                        if (use != 0 && NetNameIn(reading, a, b, use > 0 ? M : S, use > 0 ? S : M)) use = byRank ? NetNameUse1211(use) : 0;
                        if (byRank) use += SureGap131(reading, lat, basePath.words, stat.words, a, b, Tune(locked ? L"own131" : L"ms131", 100)); // v1.3.1
                        // A verb form typed alone (見なくてもいい, 勝たなくても): how often the texts have the same letters elsewhere (休みなくても, 型) is no
                        // reason to leave the verb in Kana or to take other words.
                        if (locked && Tune(L"arbVerbForm", 1) && UseLeft().empty() && VerbForm1210(stat.words)) {
                            use += Tune(L"useVerbKana", 1000) * KanaVerbs(basePath.words, stat.words, a, b);
                            if (use < 0 && !VerbForm1210(basePath.words)) use = 0;
                        }
                        logUse = (int)std::lround(use);
                        logDiff = cc - (cs < StatLattice::kInf ? cs : lat.BestCost());
                        margin = std::max(0, (int)std::lround(logDiff + use));
                    }
                    size_t bi = 0;
                    while (bi < basePath.words.size() && basePath.words[bi].start < a) ++bi;
                    bool sameCuts = true, samePos = true;
                    size_t k = wiStart;
                    for (; k < wi; ++k, ++bi) {
                        if (bi >= basePath.words.size()) { sameCuts = false; break; }
                        const StatWord& x = basePath.words[bi];
                        const StatWord& y = stat.words[k];
                        if (x.start != y.start || x.end != y.end) { sameCuts = false; break; }
                        if (x.lid != y.lid || x.rid != y.rid) samePos = false;
                    }
                    if (sameCuts && (bi < basePath.words.size() && basePath.words[bi].start < b)) sameCuts = false;
                    kind = !sameCuts ? 'X' : (samePos ? 'P' : 'H');
                    int need = threshold;
                    if (kind == 'P' && statTuning.swapExtraMargin > 0) need = (threshold >= (1 << 29)) ? threshold : threshold + statTuning.swapExtraMargin;
                    // v1.2.3: 毎月に十五日 / 十二月に十九日: Addy's lattice read the 二 of 二十… as the particle に.
                    if (locked && need > 0 && M.size() == S.size()) {
                        const size_t q = M.find(L"に十");
                        if (q != std::wstring::npos && S.compare(q, 2, L"二十") == 0) need = 0;
                    }
                    if (digitMisread) need = Tune(L"digitMargin", need);
                    // v1.2.7 (seg127): Addy's own lattice read a particle the model has here as part of a content word
                    // (フェスで|走らない / は|知らない, 妹|似合いました / に|会いました, 本山で / 本屋|まで): the model's
                    // part-of-speech connections are the better judge of such a boundary, so a smaller margin suffices.
                    if (locked && kind == 'X' && need > 0 && Tune(L"seg127", 1) != 0) {
                        const int partNeed = Tune(L"partNeed", 150);
                        bool absorbed = false;
                        for (size_t k = wiStart; k < wi && !absorbed; ++k) {
                            const StatWord& w = stat.words[k];
                            if (_mappedStat.GroupOf(w.lid) != MappedStatDict::G_PARTICLE || w.surface.empty()) continue;
                            // Case / topic particles only (not の / も / とも: 来月|の見に, 月曜|とも供養 - the model's own
                            // weak spots).
                            static constexpr std::wstring_view kCase[] = {L"は", L"が", L"を", L"に", L"へ", L"まで", L"から", L"より"};
                            bool caseP = false;
                            for (auto cp : kCase) if (w.surface == cp) { caseP = true; break; }
                            if (!caseP) continue;
                            if (M.find(w.surface) == std::wstring::npos) absorbed = true;
                        }
                        if (absorbed && partNeed < need) need = partNeed;
                    }
                    // v1.2.7 (seg127): the sentence ends right after an object (…を|はる): Addy's bare Kanji noun (春)
                    // leaves the を without a predicate; the model's verb (貼る) is taken from a smaller margin.
                    // (v1.2.8 verb128 bit 256: after に / が / で / へ as well: 紙に|はる -> 紙に春 left the に without a
                    //  predicate just the same.)
                    if (locked && b == n && a >= 1 && wi > wiStart && Tune(L"seg127", 1) != 0 &&
                        (reading[a - 1] == L'を' ||
                         ((Tune(L"verb128", 511) & 256) && std::wstring_view(L"にがでへ").find(reading[a - 1]) != std::wstring_view::npos))) {
                        bool bare = !M.empty();
                        for (wchar_t c : M) if (!((c >= 0x4E00 && c <= 0x9FFF) || c == L'々')) { bare = false; break; }
                        const uint16_t lastLid = stat.words[wi - 1].lid;
                        const uint8_t lastG = _mappedStat.GroupOf(lastLid);
                        const bool pred = lastG == MappedStatDict::G_VERB || lastG == MappedStatDict::G_AUX ||
                                          lastG == MappedStatDict::G_VERB_SUFFIX || lastG == MappedStatDict::G_VERB_DEP;
                        if (bare && pred) need = std::min(need, Tune(L"objNeed", 0));
                    }
                    // v1.2.8 (verb128 bit 2): Addy's own lattice left a verb in Hiragana (はずれた, こんでる, すみはじめて)
                    // where the model, with the same word boundaries, writes that verb with its Kanji stem and the same
                    // okurigana (外れた, 混んでる, 住み始めて). Addy's lattice has no part-of-speech connections and no
                    // inflection-aware entry for many verb forms, so its Hiragana is mostly "not found", not a notation
                    // choice: a smaller margin suffices.
                    if (locked && need > 0 && threshold < (1 << 29) && (Tune(L"verb128", 511) & 2)) {
                        size_t pre = 0;
                        while (pre < M.size() && pre < S.size() && M[pre] == S[pre]) ++pre;
                        size_t suf = 0;
                        while (suf + pre < M.size() && suf + pre < S.size() && M[M.size() - 1 - suf] == S[S.size() - 1 - suf]) ++suf;
                        const std::wstring_view mm = std::wstring_view(M).substr(pre, M.size() - pre - suf);
                        const std::wstring_view ms = std::wstring_view(S).substr(pre, S.size() - pre - suf);
                        bool kanaToKanji = !mm.empty() && !ms.empty() && ms.size() <= 2 && mm.size() <= 4;
                        for (wchar_t c : mm) if (!(c >= 0x3041 && c <= 0x3096)) kanaToKanji = false;
                        for (wchar_t c : ms) if (!((c >= 0x4E00 && c <= 0x9FFF) || c == L'々')) kanaToKanji = false;
                        if (kanaToKanji) {
                            // The model word holding the differing characters: an independent verb that starts there and
                            // goes on in Hiragana (the okurigana both renderings share).
                            // (A one-Kanji stem with its okurigana in the next word counts too: 来|た, 見|た. verb128 bit 16:
                            //  also a noun made from a verb, Kanji + okurigana: バッテリーの持ち.)
                            size_t off = 0;
                            const StatWord* vw = nullptr;
                            const int vb = Tune(L"verb128", 511);
                            for (size_t k = wiStart; k < wi; ++k) {
                                const std::wstring& ws = stat.words[k].surface;
                                if (pre < off + ws.size()) {
                                    const uint8_t g = _mappedStat.GroupOf(stat.words[k].lid);
                                    const bool tail = ws.size() > ms.size() && ws[ms.size()] >= 0x3041 && ws[ms.size()] <= 0x3096;
                                    const bool bare = ws.size() == ms.size() && (vb & 32) &&
                                                      (S.size() > pre + ms.size() && S[pre + ms.size()] >= 0x3041 && S[pre + ms.size()] <= 0x3096);
                                    if (off == pre && ws.compare(0, ms.size(), ms) == 0 &&
                                        ((g == MappedStatDict::G_VERB && (tail || bare)) ||
                                         ((vb & 16) && g == MappedStatDict::G_NOUN && tail))) vw = &stat.words[k];
                                    break;
                                }
                                off += ws.size();
                            }
                            // Not a subsidiary verb after a te-form (書き出して|みる) and not the quotative という.
                            const wchar_t before = vw && vw->start > 0 ? reading[vw->start - 1] : 0;
                            if (vw && (before == L'て' || before == L'で')) vw = nullptr;
                            if (vw && before == L'と' && reading.compare(vw->start, 2, L"いう") == 0) vw = nullptr;
                            // The Hiragana spelling must be rare for this very word: the model's own dictionary lists the
                            // same part of speech in Hiragana as well, and when that costs little more than the Kanji the
                            // Hiragana is a notation in its own right (こすった, とどめている, のせて, をめぐって).
                            // (Other word boundaries, kind 'X', only when the base holds that verb's very reading there:
                            //  はずれ|た / 外れ|た, いくつ|かかってきた / いくつか|買ってきた.)
                            const std::wstring wr = vw ? reading.substr(vw->start, vw->end - vw->start) : std::wstring();
                            if (vw && kind == 'X' && (Tune(L"verb128", 511) & 8) == 0) vw = nullptr;
                            if (vw && M.compare(pre, wr.size(), wr) != 0) vw = nullptr;
                            // v1.2.8 wave 2 (verb128b bit 1): not after the prefix お / ご: お + 連用形 is a noun of its own
                            // (おかわり, おつり, おやすみ), often in Kana, and its Kanji is another homophone question
                            // (おかわり自由 came out as お変わり自由).
                            const int v8b = Tune(L"verb128b", 0x7fffffff);
                            if (vw && (v8b & 1) && vw > &stat.words[0] && _mappedStat.GroupOf((vw - 1)->lid) == MappedStatDict::G_PREFIX) vw = nullptr;
                            if (vw) {
                                uint32_t cnt = 0;
                                const AddyStatToken* toks = _mappedStat.Lookup(wr, cnt);
                                int kc = StatLattice::kInf, hc = StatLattice::kInf;
                                for (uint32_t t = 0; toks && t < cnt; ++t) {
                                    if (toks[t].lid != vw->lid) continue;
                                    const std::wstring_view sv = _mappedStat.Surface(toks[t]);
                                    if (sv == vw->surface) kc = std::min(kc, (int)toks[t].cost);
                                    else if (sv == wr) hc = std::min(hc, (int)toks[t].cost);
                                }
                                if (kc < StatLattice::kInf && (hc >= StatLattice::kInf || hc - kc >= Tune(L"kanaVerbGap", 250)))
                                    need = std::min(need, Tune(L"kanaVerbNeed", 0));
                            }
                        }
                    }
                    // v1.2.8 (nota128 bit 1): notation only, the other way round from the curated-notation guard below:
                    // Addy's own lattice left a word in Hiragana where the model writes the same reading with Kanji
                    // (もちは / 持ちは, こんでる / 混んでる, えりの / 襟の). A smaller margin suffices (nota128kk).
                    //   The test: Addy's text is the model's words, each either as the model writes it or as its bare
                    //   reading (at least one word of 2+ kana that the model writes with Kanji). Not when Addy's Kana
                    //   comes from its curated LM (いっぱい, a deliberate Kana notation) or is a formal noun (もと, ほう).
                    if (locked && need > 0 && (Tune(L"nota128", 0x7fffffff) & 1)) {
                        static constexpr std::wstring_view kFormal[] = {L"こと", L"もの", L"ところ", L"とき", L"ため",
                            L"ほう", L"うち", L"ほか", L"あと", L"もと", L"まま", L"わけ", L"はず", L"よう", L"ころ", L"ほど"};
                        size_t off = 0;
                        bool same = true, kanaWord = false;
                        for (size_t k = wiStart; k < wi && same; ++k) {
                            const StatWord& w = stat.words[k];
                            const size_t rl = w.end - w.start;
                            if (M.compare(off, w.surface.size(), w.surface) == 0) { off += w.surface.size(); continue; }
                            bool kanji = false;
                            for (wchar_t c : w.surface) if ((c >= 0x4E00 && c <= 0x9FFF) || c == L'々') kanji = true;
                            if (kanji && rl >= 2 && M.compare(off, rl, reading, w.start, rl) == 0) {
                                const std::wstring_view wr(reading.data() + w.start, rl);
                                bool keepKana = false;
                                for (auto f : kFormal) if (wr == f) keepKana = true;
                                for (size_t pos = w.start; kanaCurated && pos < w.end && pos < kanaCurated->size(); ++pos) {
                                    if ((*kanaCurated)[pos]) keepKana = true;
                                }
                                if (keepKana) { same = false; break; }
                                off += rl; kanaWord = true; continue;
                            }
                            same = false;
                        }
                        if (same && kanaWord && off == M.size()) need = std::min(need, Tune(L"nota128kk", 400));
                    }
                    // v1.2.8 (num128 bit 64): Addy's lattice left a bare に before を (シーズンにを, 表にを) where the model
                    // reads the numeral 二: に + を is no particle sequence. (MS-IME off only: with MS-IME on, Addy's
                    // rendering is a vote of the three-way arbitration, and taking the model's region there made the two
                    // outvote MS-IME's 表二を with the model's 票二を.)
                    if (locked && !replacedOut && need > 0 && (AddyNum::gNum128 & 64) && M.size() == S.size()) {
                        const size_t q = M.find(L"にを");
                        if (q != std::wstring::npos && q > 0 && !StatLattice::IsHiragana(M[q - 1]) && S.compare(q, 2, L"二を") == 0) need = 0;
                    }
                    // v1.2.8 (seg128 bits 2 / 4): Addy's own lattice cut one word of the model into a word + the particle
                    // its last kana looks like: the noun suffix 屋 read as the particle や (ラーメン屋 -> ラーメン|や,
                    // 電気屋さん -> 電気|や|さん), or a word of two kana read as a one-Kanji noun + particle (メモ -> 目|も).
                    // The model's connections are the better judge of such a boundary, so a smaller margin suffices.
                    const int seg128 = Tune(L"seg128", 255);
                    // v1.2.8 wave 2 (ADDY_TUNE seg128b, bits; 0 = as before): 1 = no seg128 bit 64 when the model left the
                    // whole region unconverted; 2 / 4 / 8 = okurigana-only regions take the fuller spelling (both below).
                    const int seg128b = Tune(L"seg128b", 15);
                    // v1.2.8 (seg128 bit 64): Addy's own lattice wrote a Katakana word the model does not have there, and
                    // the model cuts the region elsewhere (オネエチャン / お姉ちゃん, モームリなく / も無理なく, 行ったラブカに /
                    // 行ったら部下に, ヒャッコ / 百個): on the development sets the model was right in every such region.
                    // (seg128b bit 1: not when the model's text is the region's bare reading - the model then has no word
                    //  for it either (いやいやき / イヤイヤ期), and the usual margin decides.)
                    if (locked && kind == 'X' && need > 0 && (seg128 & 64) &&
                        !((seg128b & 1) && S.size() == b - a && reading.compare(a, b - a, S) == 0)) {
                        auto kata = [](wchar_t c) { return (c >= 0x30A1 && c <= 0x30F6) || c == 0x30FC; };
                        for (size_t q = 0; q < M.size();) {
                            if (!kata(M[q])) { ++q; continue; }
                            size_t e = q;
                            while (e < M.size() && kata(M[e])) ++e;
                            if (e - q >= 2 && S.find(M.substr(q, e - q)) == std::wstring::npos) {
                                need = std::min(need, Tune(L"kataNeed", 0));
                                break;
                            }
                            q = e;
                        }
                    }
                    // v1.2.8 (seg128 bit 128): ... and the other way round, a Katakana word only the model has (寝た / ネタ,
                    // どこも / ドコモ, 島の / シマノ, 漫画 / マンが, 降りたい駅 / オリ体液) needs twice the usual margin: of
                    // such regions the model won on the development sets with a margin below 1000, it was right only in メモ /
                    // 目も (settled below); real loanwords (プリント, リスト, プレゼント, ハマる, デモ) came with 1290 and more.
                    if (locked && kind == 'X' && (seg128 & 128)) {
                        auto kata = [](wchar_t c) { return (c >= 0x30A1 && c <= 0x30F6) || c == 0x30FC; };
                        for (size_t q = 0; q < S.size();) {
                            if (!kata(S[q])) { ++q; continue; }
                            size_t e = q;
                            while (e < S.size() && kata(S[e])) ++e;
                            if (e - q >= 2 && M.find(S.substr(q, e - q)) == std::wstring::npos) {
                                need = std::max(need, Tune(L"kataStatNeed", 1000));
                                break;
                            }
                            q = e;
                        }
                    }
                    if (locked && kind == 'X' && need > 0 && (seg128 & 6)) {
                        const int splitNeed = Tune(L"splitNeed", 150);
                        auto isKanjiCh = [](wchar_t c) { return (c >= 0x4E00 && c <= 0x9FFF) || c == L'々'; };
                        for (size_t x = 0; x < basePath.words.size() && need > splitNeed; ++x) {
                            const StatWord& pw = basePath.words[x];
                            if (pw.start < a || pw.end > b || pw.end - pw.start != 1) continue;
                            if (_mappedStat.GroupOf(pw.lid) != MappedStatDict::G_PARTICLE) continue;
                            const StatWord* y = nullptr; // the model's word that ends with this particle's kana
                            for (size_t k = wiStart; k < wi; ++k) if (stat.words[k].end == pw.end) { y = &stat.words[k]; break; }
                            if (!y || y->start >= pw.start || y->surface.empty()) continue;
                            const uint8_t gy = _mappedStat.GroupOf(y->lid);
                            if ((seg128 & 2) && pw.surface == L"や" && y->surface.back() == L'屋' &&
                                (gy == MappedStatDict::G_NOUN_SUFFIX || gy == MappedStatDict::G_NOUN))
                                need = splitNeed;
                            if ((seg128 & 4) && x > 0 && y->start + 2 == pw.end &&
                                (gy == MappedStatDict::G_NOUN || gy == MappedStatDict::G_SAHEN)) {
                                const StatWord& nw = basePath.words[x - 1];
                                if (nw.start == y->start && nw.end == pw.start && nw.surface.size() == 1 && isKanjiCh(nw.surface[0]) &&
                                    _mappedStat.GroupOf(nw.lid) == MappedStatDict::G_NOUN)
                                    need = splitNeed;
                            }
                        }
                    }
                    // v1.2.8 wave 2 (seg128b bits 2 / 4 / 8): notation only, okurigana. The two renderings have the same words
                    // (kind H / P) with the same Kanji and Katakana in the same order and differ in Hiragana only (振込 /
                    // 振り込み, 引越し先 / 引っ越し先, 曇 / 曇り, 申込み / 申し込み, 支払期限 / 支払い期限). The fuller
                    // okurigana - the main rule of the official 送り仮名の付け方 - was the right one in nearly all such
                    // regions of the development sets, whichever side wrote it; the margin between two spellings of one
                    // word only mirrors how much text with the shortened forms each side learned from.
                    //   bit 2: the model's spelling is the fuller one -> taken from any margin (okuriNeed 0);
                    //   bit 4: Addy's is -> kept up to okuriKeep (1000): a few nouns are written without okurigana (隣,
                    //          話, 光), and the model's margin for those (お隣り / お隣 1477) was larger.
                    //   (MS-IME off only, as num128 bit 64 above.)
                    if (locked && !replacedOut && (kind == 'H' || kind == 'P') && (seg128b & 6) && threshold < (1 << 29)) {
                        std::wstring km, ks;
                        int hm = 0, hs = 0;
                        bool kanji = false;
                        for (wchar_t c : M) {
                            if (c >= 0x3041 && c <= 0x3096) ++hm;
                            else { km += c; if ((c >= 0x4E00 && c <= 0x9FFF) || c == L'々') kanji = true; }
                        }
                        for (wchar_t c : S) { if (c >= 0x3041 && c <= 0x3096) ++hs; else ks += c; }
                        if (kanji && km == ks && hs > hm && (seg128b & 2)) {
                            // (bit 8: only when each word the model spells otherwise has no fuller spelling in the model's
                            //  dictionary - not a half form such as 振込み next to 振り込み.)
                            bool fullest = true;
                            if (seg128b & 8) {
                                size_t bj = 0;
                                while (bj < basePath.words.size() && basePath.words[bj].start < a) ++bj;
                                for (size_t k = wiStart; k < wi && fullest; ++k, ++bj) {
                                    const StatWord& y = stat.words[k];
                                    if (bj < basePath.words.size() && basePath.words[bj].surface == y.surface) continue;
                                    std::wstring sk;
                                    int hy = 0;
                                    for (wchar_t c : y.surface) { if (c >= 0x3041 && c <= 0x3096) ++hy; else sk += c; }
                                    uint32_t cnt = 0;
                                    const AddyStatToken* toks = _mappedStat.Lookup(reading.substr(y.start, y.end - y.start), cnt);
                                    for (uint32_t t = 0; toks && t < cnt && fullest; ++t) {
                                        const std::wstring_view sv = _mappedStat.Surface(toks[t]);
                                        std::wstring sk2;
                                        int h2 = 0;
                                        for (wchar_t c : sv) { if (c >= 0x3041 && c <= 0x3096) ++h2; else sk2 += c; }
                                        if (sk2 == sk && h2 > hy) fullest = false;
                                    }
                                }
                            }
                            if (fullest) need = std::min(need, Tune(L"okuriNeed", 0));
                        }
                        if (kanji && km == ks && hm > hs && (seg128b & 4)) need = std::max(need, Tune(L"okuriKeep", 1000));
                    }
                    useStat = margin >= need;
                    logNeed = need;
                }
                // A word the base chose because of the word before it (ギターを|弾く) stays.
                // v1.2.8 (seg128 bit 32): ... unless the model cuts the region elsewhere and by a wide margin: the locked
                // phrase then rests on a wrong segmentation (日気を|付ける / 日記を|つける, 辞めた|糸 / 辞めたいと).
                const bool lockBypass = kind == 'X' && margin >= Tune(L"lockBypassX", 2000) && (Tune(L"seg128", 255) & 32);
                if (useStat && locked && !lockBypass) {
                    for (size_t pos = a; pos < b && pos < locked->size(); ++pos) {
                        if ((*locked)[pos]) { useStat = false; kind = 'L'; break; }
                    }
                }
                // The contextual-homophone table agrees with the base about a clause in this region (音楽を|聴く).
                if (useStat && statTuning.lockContextClauses && !lockBypass) {
                    std::wstring ctxSurf;
                    for (size_t k = ciStart; k < ci && useStat; ++k) {
                        if (k == 0 || msSurf[k].empty() || msSurf[k - 1].empty()) continue;
                        ctxSurf.clear();
                        if (LookupContextualHomophone(msSurf[k - 1], msClauses[k], ctxSurf) && ctxSurf == msSurf[k]) {
                            useStat = false; kind = 'L';
                        }
                    }
                }
                // Notation only: the base spells a word in Kanji where the model writes Kana (夜ご飯 / 夜ごはん,
                // 何か / なにか, 気付か / 気づか), and the base's spelling comes from Addy's curated LM.
                if (useStat && curated && margin >= 0 && margin < statTuning.notationBypassMargin) {
                    size_t pre = 0;
                    while (pre < M.size() && pre < S.size() && M[pre] == S[pre]) ++pre;
                    size_t suf = 0;
                    while (suf + pre < M.size() && suf + pre < S.size() && M[M.size() - 1 - suf] == S[S.size() - 1 - suf]) ++suf;
                    std::wstring_view mm = std::wstring_view(M).substr(pre, M.size() - pre - suf);
                    std::wstring_view ms = std::wstring_view(S).substr(pre, S.size() - pre - suf);
                    auto allHira = [](std::wstring_view t) {
                        if (t.empty()) return false;
                        for (wchar_t c : t) if (!(c >= 0x3041 && c <= 0x3096)) return false;
                        return true;
                    };
                    auto allKanji = [](std::wstring_view t) {
                        if (t.empty()) return false;
                        for (wchar_t c : t) if (!((c >= 0x4E00 && c <= 0x9FFF) || c == L'々')) return false;
                        return true;
                    };
                    // (Only Kanji -> Kana. The other direction, Addy's Kana -> the model's Kanji, is mostly Addy having
                    //  left a word unconverted: keeping it cost 1.4 points on the 30,400-sentence sim.)
                    if (allKanji(mm) && allHira(ms)) {
                        for (size_t pos = a; pos < b && pos < curated->size(); ++pos) {
                            if ((*curated)[pos]) { useStat = false; kind = 'N'; break; }
                        }
                    }
                }
                // v1.2.3: Addy's own lattice wrote a verb in Kanji (あと十分で着く, トラックがまだ着かない, コンビニに寄る)
                // and the model only prefers the same verb in Hiragana (つく, つかない, よる): its bare word-frequency
                // prior, which the many auxiliary uses of つく / よる / おく inflate. The Kanji stays.
                if (useStat && locked && kind == 'P' && margin >= 0 && margin < Tune(L"verbKanaMargin", 3000)) {
                    size_t pre = 0;
                    while (pre < M.size() && pre < S.size() && M[pre] == S[pre]) ++pre;
                    size_t suf = 0;
                    while (suf + pre < M.size() && suf + pre < S.size() && M[M.size() - 1 - suf] == S[S.size() - 1 - suf]) ++suf;
                    const std::wstring_view mm = std::wstring_view(M).substr(pre, M.size() - pre - suf);
                    const std::wstring_view ms = std::wstring_view(S).substr(pre, S.size() - pre - suf);
                    bool kanjiToKana = !mm.empty() && !ms.empty() && mm.size() <= 2;
                    for (wchar_t c : mm) if (!((c >= 0x4E00 && c <= 0x9FFF) || c == L'々')) kanjiToKana = false;
                    for (wchar_t c : ms) if (!(c >= 0x3041 && c <= 0x3096)) kanjiToKana = false;
                    // Only after に / で / へ / と, a condition (上れば, 着いたら, 行って) or an adverb (まだ, もうすぐ): after
                    // が / も / a bare noun the Hiragana is usually right (シミがついた, 傷もついていた, 既読つかない).
                    const wchar_t before = pre > 0 ? M[pre - 1] : (a > 0 ? reading[a - 1] : 0);
                    if (std::wstring_view(L"にでへとばらてだぐ").find(before) == std::wstring_view::npos || before == 0) kanjiToKana = false;
                    if (kanjiToKana) {
                        // the model's word that holds the differing characters must be an independent verb, one of
                        // those the model un-converts wrongly (着く, 寄る, 置く, 会う, 鳴る); never the particle について.
                        static constexpr std::wstring_view kVerbs = L"着寄置会鳴";
                        bool plainVerb = mm.size() == 1 && kVerbs.find(mm[0]) != std::wstring_view::npos &&
                                         S.compare(pre, 3, L"ついて") != 0;
                        size_t off = 0;
                        for (size_t k = wiStart; k < wi && plainVerb; ++k) {
                            const size_t len = stat.words[k].surface.size();
                            if (pre < off + len) {
                                if (!(stat.words[k].lid >= 577 && stat.words[k].lid <= 856)) plainVerb = false;
                                break;
                            }
                            off += len;
                        }
                        if (plainVerb) { useStat = false; kind = 'V'; }
                    }
                }
                // Numerals: the base wrote Arabic digits (10分, 6時) where the model writes Kanji numerals (十分, 六時).
                // That is a notation choice, not an error; the base keeps it (the model has no digit tokens at all,
                // so such a rendering usually counts as unreachable: margin -1).
                if (useStat && statTuning.keepBaseDigits) {
                    auto isD = [](wchar_t c) { return (c >= L'0' && c <= L'9') || (c >= 0xFF10 && c <= 0xFF19); };
                    bool dM = false, dS = false;
                    for (wchar_t c : M) if (isD(c)) { dM = true; break; }
                    for (wchar_t c : S) if (isD(c)) { dS = true; break; }
                    if (dM && !dS && !digitMisread) useStat = false;
                }
                // The weak-spot filters stop applying once the base rendering is far outside what the model accepts.
                if (useStat && weakSpotFilters && margin >= 0 && margin < statTuning.filterBypassMargin) {
                    auto isK = [](wchar_t c) { return (c >= 0x4E00 && c <= 0x9FFF) || c == L'々'; };
                    auto isH = [](wchar_t c) { return c >= 0x3041 && c <= 0x3096; };
                    auto isD = [](wchar_t c) { return (c >= L'0' && c <= L'9') || (c >= 0xFF10 && c <= 0xFF19); };
                    size_t kM = 0, kS = 0;
                    bool dM = false, dS = false, hS = false;
                    for (wchar_t c : M) { if (isK(c)) ++kM; if (isD(c)) dM = true; }
                    for (wchar_t c : S) { if (isK(c)) ++kS; if (isD(c)) dS = true; if (isH(c)) hS = true; }
                    if (statTuning.keepMsMoreKanji && kS < kM) useStat = false;
                    if (statTuning.keepMsInflected && !hS && kS > 0 && !M.empty() && isH(M.back()) && kM > 0) useStat = false;
                    if (statTuning.keepMsNoDigit && dS && !dM) useStat = false;
                }
            }
            if (statArbLogOn && (!mKnown || M != S)) {
                StatArbRecord r;
                r.reading = reading.substr(a, b - a); r.ms = mKnown ? M : std::wstring(L"?"); r.stat = S;
                r.margin = margin; r.usedStat = useStat; r.kind = kind;
                r.use = logUse; r.costDiff = logDiff; r.need = logNeed;
                statArbLog.push_back(std::move(r));
            }
            if (useStat && wi > wiStart) {
                changed = true;
                if (replacedOut) for (size_t pos = a; pos < b; ++pos) (*replacedOut)[pos] = 1;
                std::wstring cr, cs;
                for (size_t k = wiStart; k < wi; ++k) {
                    cr.append(reading, stat.words[k].start, stat.words[k].end - stat.words[k].start);
                    cs += stat.words[k].surface;
                    if (segCut[stat.words[k].end] || k + 1 == wi) {
                        outClauses.push_back(std::move(cr)); outSurf.push_back(std::move(cs));
                        cr.clear(); cs.clear();
                    }
                }
            } else {
                for (size_t k = ciStart; k < ci; ++k) { outClauses.push_back(msClauses[k]); outSurf.push_back(msSurf[k]); }
            }
            a = b;
        }
        if (changed) { msClauses.swap(outClauses); msSurf.swap(outSurf); }
    }

    // Whole-sentence statistical conversion: best path + clause segmentation. `lat` stays valid for
    // ConstrainedCost() queries about the same reading.
    // follows (v1.2.11): `reading` comes right after the text committed before (leftText).
    bool StatDecode(const std::wstring& reading, StatResult& out, StatLattice& lat, bool enableLearning = true, bool follows = false) const {
        if (follows) {
            _leftNext = reading.substr(0, 8);
            if (Tune(L"left1211", 3) & 2) if (const LeftKnown* l = LeftWords()) lat.leftRid = l->rid;
            _rankOpen = _rankSolo = false;
        }
        if (!BuildStat(reading, lat, enableLearning) || !lat.Best(out)) return false;
        RankByUsage(lat, out, follows); // v1.2.10
        return true;
    }
    bool BuildStat(const std::wstring& reading, StatLattice& lat, bool enableLearning) const {
        if (!_mappedStat.IsOpen() || reading.empty() || reading.size() > StatLattice::kMaxReading) return false;
        std::vector<StatExtraWord> extras;
        CollectStatExtras(reading, extras, enableLearning);
        // v1.2.7 (ADDY_TUNE seg127=0 turns them all off): see StatLattice::omitPen / omitNN / counterVerb.
        if (Tune(L"seg127", 1) != 0) {
            lat.omitPen = Tune(L"omitPen", 1000);
            lat.omitMask = Tune(L"omitMask", 1);
            lat.omitNN = Tune(L"omitNN", 0);
            lat.counterVerb = Tune(L"counterVerb", 1500);
            // ... only right after a numeral phrase NumberPhrase.h is sure of (ごめん|きをつける is no 五面).
            if (lat.counterVerb) {
                lat.numEnd.assign(reading.size() + 1, 0);
                for (const auto& ph : NumberPhrases(reading, false))
                    if (ph.end <= reading.size() && ph.kanji != L"いっぱい") lat.numEnd[ph.end] = 1;  // (v1.2.9: not the kana いっぱい)
            }
        }
        // v1.2.8 (ADDY_TUNE seg128, bits; 0 = all off): 1 = StatLattice::absorbPen, 2 / 4 = ArbitrateMsWithStat (屋 / メモ),
        // 8 = PolishTopCandidate G41 (function phrases), 16 = G1 (real volitionals only), 32 = locks yield to a wide 'X' margin,
        // 64 / 128 = ArbitrateMsWithStat (a Katakana word only Addy's / only the model's rendering has).
        if (Tune(L"seg128", 255) & 1) {
            constexpr int G = 1;
            lat.absorbPen = Tune(L"absorbPen", 700);
            lat.absorbMask = Tune(L"absorbMask", 1);
            lat.absorbPrev = (uint32_t)Tune(L"absorbPrev", (G << MappedStatDict::G_NOUN) | (G << MappedStatDict::G_SAHEN) |
                (G << MappedStatDict::G_PROPER) | (G << MappedStatDict::G_PRONOUN) | (G << MappedStatDict::G_ADV_NOUN));
            lat.absorbNext = (uint32_t)Tune(L"absorbNext", (G << MappedStatDict::G_NOUN) | (G << MappedStatDict::G_SAHEN) |
                (G << MappedStatDict::G_PROPER) | (G << MappedStatDict::G_NA_ADJ));
            lat.absorbMinLen = Tune(L"absorbMinLen", 2);
        }
        // v1.2.9 (ADDY_TUNE seg129, bits; default 255, 0 = as v1.2.8): 1 = a collocation prefix row whose second word is a
        // whole noun takes only a rest that can follow it (NounRestOk129), 2 = StatLattice::numPrefixPen (約 + a word that
        // is no numeral), 4 = Convert 7.11: no whole noun + a Kana tail that cannot follow it as #1 (NounTailBad129).
        const int seg129 = Tune(L"seg129", 255);
        if (seg129 & 2) lat.numPrefixPen = Tune(L"numPrefixPen", 2000);
        // v1.2.10 (ADDY_TUNE seg1210, bits; 0 = as v1.2.9): word-boundary rules of the lattice (Seg1210.h).
        lat.seg1210 = Tune(L"seg1210", 0x7fffffff);
        lat.segHeadPen = Tune(L"segHeadPen", 2500);
        lat.segHeadMin = Tune(L"segHeadMin", 4700);
        lat.segTailPen = Tune(L"segTailPen", 2000);
        lat.segPairBonus = Tune(L"segPairBonus", 2500);
        lat.segPairBonus0 = Tune(L"segPairBonus0", 2500);
        lat.segPairMask = Tune(L"segPairMask", 15);
        lat.segHomeCap = Tune(L"segHomeCap", 4700);
        // ... a buzzword is #1 of its clause whatever the sentence conversion says, so the pair rule leaves such a word to rule
        // G41 of PolishTopCandidate, as in v1.2.9.
        lat.isBuzzword = [](std::wstring_view r) { const auto* te = AddyTrending::Find(r); return te && !te->ambiguous; };
        // v1.2.8 (ADDY_TUNE pref128, bit sum; 0 turns both off): word priors on the model's own tokens
        // (StatLattice::WordPrior). 1 = honorific お / ご (お呼びです, ご指摘, お車), 2 = proper nouns (rare place /
        // organisation names for common words: 刈田店 -> 買った店, ドコモ -> どこも; frequent surnames: 担当、佐藤).
        {
            const int pref = Tune(L"pref128", 3);
            if (pref & 1) {
                lat.honorVerbPen = Tune(L"honorVerb", 3000);
                lat.honorKanjiPen = Tune(L"honorKanji", 1000);
                lat.honorKanaPen = Tune(L"honorKana", 2000);
            }
            if (pref & 2) {
                lat.properPen[0] = Tune(L"propPenG", 500);
                lat.properPen[1] = Tune(L"propPenP", 500);
                lat.properPen[2] = Tune(L"propPenL", 500);
                lat.properPen[3] = Tune(L"propPenO", 500);
                lat.properMinCost = Tune(L"propMin", 2000);
                lat.properRelief = Tune(L"propRelief", 1) != 0;
                lat.properMinLen = (size_t)Tune(L"propMinLen", 2);
                lat.properTwin = Tune(L"propTwin", 2);
                lat.properFamous = Tune(L"propFamous", 1000);
                lat.properFamousMax = Tune(L"propFamousMax", 3000);
            }
        }
        // v1.2.8 (ADDY_TUNE vocab128, bits; 0 = all off): 1 = curated everyday words (Vocab.h) join the lattice at the
        // cost StatLattice::VocabCost gives them.
        if (Tune(L"vocab128", 1) & 1) {
            CollectVocabExtras(reading, extras);
            if (const int cost = Tune(L"letters134", 1200); cost > 0) CollectInitialisms134(reading, extras, cost);
            // v1.3.1 (ADDY_TUNE vocab131, 0 = off): the larger table, with limits of its own
            _terms131 = Tune(L"vocab131", 1) != 0; _dict131 = Tune(L"dict131", 1) != 0; _splitTerms131 = Tune(L"parts131", 1) != 0;
            if (_terms131) CollectVocabExtras(reading, extras, true);
            lat.vocabMargin131 = Tune(L"vocabMargin131", 500); lat.vocabMax131 = Tune(L"vocabMax131", 4500); lat.vocabMin131 = Tune(L"vocabMin131", 3000); lat.vocabCare131 = Tune(L"vocabCare131", 1000);
            lat.phrase131 = Tune(L"phrase131", 1) != 0; lat.phraseSlack131 = Tune(L"phraseSlack131", 300); lat.phraseCap131 = Tune(L"phraseCap131", 1300); lat.nameCap131 = Tune(L"nameCap131", 800);
            lat.dictMargin131 = Tune(L"dictMargin131", 0); lat.dictMax131 = Tune(L"dictMax131", 6000); lat.dictMin131 = Tune(L"dictMin131", 3500);
            lat.vocabMargin = Tune(L"vocabMargin", 500);
            lat.vocabMax = Tune(L"vocabMax", 5000);
            lat.vocabMin = Tune(L"vocabMin", 3000);
            lat.vocabKeep = Tune(L"vocabKeep", 1);
            lat.vocabOrd = Tune(L"vocabOrd", 6000);
            lat.vocabPredKeep = Tune(L"vocabPredKeep", 1);
            lat.vocabPredSlack = Tune(L"vocabPredSlack", 300);
        }
        // v1.2.11 (ADDY_TUNE misread1211, 0 = off): readings people often type instead of the right one (Misread.h).
        if (Tune(L"misread1211", 1)) CollectMisreadExtras(reading, Tune(L"misPen", -300), extras);
        // v1.3.2 (ADDY_TUNE dialect132, 0 = off): words of dialects and of casual speech (Dialect132.h).
        if (Tune(L"dialect132", 1)) CollectDialectExtras(reading, Tune(L"dialPen", 0), extras);
        // v1.2.9 (ADDY_TUNE prior129, 0 = off): everyday word priors (Prior.h), scaled by priorScale percent.
        lat.priorScale = Tune(L"prior129", 1) ? Tune(L"priorScale", 100) : 0;
        lat.priorStartOnly = (Tune(L"prior129", 1) & 2) != 0;
        return lat.Build(_mappedStat, reading, extras);
    }

    size_t GetLmEntryCount() const {
        return _mappedLm.IsOpen() ? (size_t)_mappedLm.TotalCount() : 0;
    }

    size_t GetNetDictWordCount() const {
        return _mappedNet.IsOpen() ? (size_t)_mappedNet.TotalEntries() : 0;
    }

    size_t GetExtraDictWordCount() const {
        return _mappedExtra.IsOpen() ? (size_t)_mappedExtra.TotalEntries() : 0;
    }

    bool HasSystemWord(const std::wstring& reading) const {
        if (_mappedJp.IsOpen() && _mappedJp.Contains(reading)) return true;
        if (_mappedNet.IsOpen() && _mappedNet.Contains(reading)) return true;
        if (_mappedExtra.IsOpen() && _mappedExtra.Contains(reading)) return true;
        return _systemDict.find(reading) != _systemDict.end();
    }

    bool HasUserWord(const std::wstring& reading, const std::wstring& rawAscii) {
        ReloadUserDictIfChanged();
        if (!rawAscii.empty() && _userKeyDict.find(ToLower(rawAscii)) != _userKeyDict.end()) return true;
        if (!reading.empty() && _userDict.find(reading) != _userDict.end()) return true;
        if (!rawAscii.empty() && _userDict.find(rawAscii) != _userDict.end()) return true;
        return false;
    }

    bool IsEnglishWord(const std::wstring& word) const {
        if (word.empty()) return false;
        std::wstring lower = ToLower(word);
        if (_mappedEn.IsOpen()) {
            std::string ascii;
            ascii.reserve(lower.size());
            for (wchar_t c : lower) {
                if (c >= L'a' && c <= L'z') ascii.push_back((char)c);
                else return false;
            }
            if (GetDictionary().English().ContainsLowerAscii(ascii)) return true;
        }
        return _englishWords.find(lower) != _englishWords.end();
    }

    // v1.2.10 (curated1210 bit 16): the English word list is so large that it holds the romaji of everyday phrases: tanega (種が),
    // panga (パンが), tannide (単位で), chirino (地理の). A noun with its particle, or a verb form, that the model finds ordinary
    // is Japanese, except the English words people type.
    bool IsEverydayPhrase1210(const std::wstring& lower, const std::wstring& kana) const {
        if (kana.size() > 8) return false;
        static const std::unordered_set<std::wstring> kEnglish = {
            L"shade", L"rode", L"jade", L"fade", L"made", L"wade", L"side", L"hide", L"ride", L"wide", L"tide", L"guide", L"inside", L"beside",
            L"decide", L"decade", L"decode", L"cede", L"code", L"mode", L"node", L"nude", L"dude", L"june", L"erode", L"nomade", L"comade",
            L"econo", L"dino", L"casino", L"piano", L"domino", L"merino", L"mono", L"nano", L"junto", L"auto", L"into", L"onto", L"photo",
            L"tomato", L"potato", L"veto", L"ditto", L"pinto", L"moto", L"yoga", L"saga", L"mega", L"sega", L"omega", L"toga", L"mini",
            L"bikini", L"panini", L"beano", L"bade", L"jude", L"amide", L"imide", L"gironde", L"amiga", L"note", L"site", L"gate", L"date"};
        if (kEnglish.count(lower)) return false;
        for (size_t i = 0; i < lower.size(); ++i) if (lower[i] == L'c' && (i + 1 == lower.size() || lower[i + 1] != L'h')) return false;
        StatResult r;
        StatLattice lat;
        if (!StatDecode(kana, r, lat, false) || r.words.empty() || lat.BestCost() > Tune(L"phraseMax", 8300)) return false;
        const uint8_t g0 = _mappedStat.GroupOf(r.words[0].lid);
        if (g0 == MappedStatDict::G_VERB || g0 == MappedStatDict::G_ADJ) return true;
        if (r.words.size() < 2 || g0 == MappedStatDict::G_PARTICLE || g0 == MappedStatDict::G_AUX) return false;
        for (size_t k = 1; k < r.words.size(); ++k) {
            const uint8_t g = _mappedStat.GroupOf(r.words[k].lid);
            if (g != MappedStatDict::G_PARTICLE && g != MappedStatDict::G_AUX) return false;
        }
        return true;
    }

    bool IsLikelyEnglish(const std::wstring& rawAscii) const {
        if (rawAscii.empty()) return false;

        bool hasUpper = false;
        bool hasDigitOrSym = false;
        std::wstring lower = ToLower(rawAscii);

        for (wchar_t c : rawAscii) {
            if (c >= L'A' && c <= L'Z') hasUpper = true;
            else if ((c >= L'0' && c <= L'9') || c == L'_' || c == L'@' || c == L':') hasDigitOrSym = true;
        }

        if (hasUpper) return !Slip1210(rawAscii);
        if (hasDigitOrSym) {
            // Do NOT treat mixed digit+Japanese romaji (e.g. "1gatsu", "2026nen", "kyouha3ji") or math ("1+2=") as English!
            bool hasMathOp = (rawAscii.find(L'=') != std::wstring::npos || rawAscii.find(L'+') != std::wstring::npos ||
                              rawAscii.find(L'*') != std::wstring::npos || rawAscii.find(L'(') != std::wstring::npos);
            if (hasMathOp) return false;
            std::wstring lettersOnly;
            for (wchar_t c : lower) {
                if (c >= L'a' && c <= L'z') lettersOnly += c;
            }
            if (!lettersOnly.empty() && !IsEnglishWord(lettersOnly)) {
                std::wstring tmpK;
                if (_romajiHelper.ConvertsCleanlyToKana(lettersOnly, tmpK) && !tmpK.empty()) {
                    return false; // e.g. 1gatsu, 2026nen, kyouha3ji -> Japanese with half-width digits!
                }
            }
            return true;
        }

        // Avoid misclassifying short lowercase Japanese romaji as English
        std::wstring cleanKana;
        // pre.13 sim r3: "kimurasann,henshinga..." (romaji with a comma typed for 、) is Japanese, not English.
        std::wstring lowerNoPunct;
        for (wchar_t c : lower) {
            if (c != L',' && c != L'.' && c != L'!' && c != L'?') lowerNoPunct += c;
        }
        bool isCleanKana = !lowerNoPunct.empty() && _romajiHelper.ConvertsCleanlyToKana(lowerNoPunct, cleanKana);
        if (isCleanKana) {
            if (lower.size() <= 2) return false;
            if (HasSystemWord(cleanKana) || _userDict.find(cleanKana) != _userDict.end()) {
                return false;
            }
            if (CuratedOn(16) && IsEverydayPhrase1210(lower, cleanKana)) return false;
        }

        if (IsEnglishWord(lower)) return true;

        // pre.13 sim: lowercase input that converts cleanly to kana and is not itself an English word is
        // Japanese romaji. The cluster heuristics below ("ing", "ment", "ness") otherwise misfire on
        // ordinary sentences such as "henshingaosoku..." / "komentoarigatou..." / "chokinga...".
        if (isCleanKana) return false;

        // Non-Japanese English patterns
        if (lower.find(L'q') != std::wstring::npos) return true;
        for (size_t i = 0; i < lower.size(); ++i) {
            if (lower[i] == L'c' && i + 1 < lower.size()) {
                wchar_t nxt = lower[i + 1];
                if (nxt != L'h' && nxt != L'y' && nxt != L'c') return true;
            }
        }
        static const wchar_t* kEnglishClusters[] = {
            L"th", L"ph", L"gh", L"ck", L"wh", L"str", L"spr", L"scr",
            L"pl", L"pr", L"tr", L"dr", L"cr", L"br", L"fr", L"gr",
            L"bl", L"cl", L"fl", L"gl", L"sl", L"sp", L"st", L"sk", L"sw",
            L"tion", L"ment", L"ness", L"able", L"ible", L"ing", L"ight", L"ould", L"ious", L"eous"
        };
        if (lower.size() >= 3) {
            for (const wchar_t* pat : kEnglishClusters) {
                if (lower.find(pat) != std::wstring::npos) return true;
            }
        }
        return false;
    }

    // Canonical IT / brand casing helper for natural English display in mixed EN+JP sentences
    static std::wstring GetCanonicalEnglishCase(const std::wstring& word) {
        std::wstring lower = ToLower(word);
        static const std::unordered_map<std::wstring, std::wstring> kBrandMap = {
            { L"google", L"Google" }, { L"github", L"GitHub" }, { L"iphone", L"iPhone" },
            { L"ipad", L"iPad" }, { L"macos", L"macOS" }, { L"ios", L"iOS" },
            { L"windows", L"Windows" }, { L"python", L"Python" }, { L"javascript", L"JavaScript" },
            { L"typescript", L"TypeScript" }, { L"vscode", L"VSCode" }, { L"chatgpt", L"ChatGPT" },
            { L"openai", L"OpenAI" }, { L"youtube", L"YouTube" }, { L"twitter", L"Twitter" },
            { L"discord", L"Discord" }, { L"docker", L"Docker" }, { L"linux", L"Linux" },
            { L"android", L"Android" }, { L"chrome", L"Chrome" }, { L"gemini", L"Gemini" },
            { L"claude", L"Claude" }, { L"react", L"React" }, { L"rust", L"Rust" },
            { L"swift", L"Swift" }, { L"kotlin", L"Kotlin" }, { L"java", L"Java" },
            { L"html", L"HTML" }, { L"css", L"CSS" }, { L"sql", L"SQL" },
            { L"json", L"JSON" }, { L"xml", L"XML" }, { L"yaml", L"YAML" },
            { L"api", L"API" }, { L"url", L"URL" }, { L"ime", L"IME" },
            { L"sdk", L"SDK" }, { L"ide", L"IDE" }, { L"cli", L"CLI" },
            { L"gui", L"GUI" }, { L"llm", L"LLM" }, { L"mcp", L"MCP" },
            { L"cpu", L"CPU" }, { L"gpu", L"GPU" }, { L"ram", L"RAM" },
            { L"ssd", L"SSD" }, { L"usb", L"USB" }, { L"http", L"HTTP" },
            { L"https", L"HTTPS" }, { L"ssh", L"SSH" }, { L"git", L"Git" },
            { L"aws", L"AWS" }, { L"gcp", L"GCP" }, { L"ai", L"AI" }, { L"pc", L"PC" },
            { L"addy", L"Addy" }, { L"excel", L"Excel" }, { L"slack", L"Slack" },
            { L"notion", L"Notion" }, { L"figma", L"Figma" }, { L"zoom", L"Zoom" },
            { L"line", L"LINE" }, { L"nvidia", L"NVIDIA" }, { L"apple", L"Apple" }
        };
        auto it = kBrandMap.find(lower);
        if (it != kBrandMap.end()) return it->second;
        return word;
    }

    // Mozc-style Viterbi DP Lattice: global unigram + POS-transition cost minimization!
    // Simultaneously finds optimal clause segmentation AND kanji conversion (honoring UserDict & Learning inside sentences!).
    struct ViterbiNode {
        size_t start = 0;
        size_t end = 0;
        std::wstring reading;
        std::wstring surface;
        int kind = 0; // 0=BOS, 1=UserOrLearn, 2=Content, 3=Particle, 4=Aux, 5=Unknown
        // v1.2.1: where the word came from: 1 = contextual-homophone table / curated phrase collocation
        // (ギターを|弾く), 2 = LM bigram, 4 = pre-trained LM unigram, 8 = buzzword dictionary (Claude, アルハラ),
        // 16 = net dictionary. Used when the statistical model wants to replace Addy's rendering
        // (DictionaryEngine::ArbitrateMsWithStat, StatTuning::lockContextWords).
        uint8_t ctx = 0;
    };

    // Mozc / azooKey-inspired branch-free 8-state POS Connection Cost Matrix (L1 cache resident!)
    // States: 0=BOS, 1=UserOrLearn, 2=Noun, 3=Particle, 4=Aux, 5=Unknown, 6=VerbAdj, 7=Prefix
    static inline int ViterbiTransitionCost(int prevKind, int nextKind) {
        static constexpr int kTrans[8][8] = {
            // to:  BOS  Usr  Noun Part Aux  Unk  Verb Pref
            /*BOS */ {  0,   0,   0, 600, 450,   0,   0, -20 },
            /*Usr */ { 60, 180, 180,-140,-120,  60,  80, 120 },
            /*Noun*/ { 60, 180, 180,-145,-115,  60,  70, 140 },
            /*Part*/ { 60,-110,-110, 480,  40,  60,-150, -80 },
            /*Aux */ { 60,  60,  60, -40, -60,  60,  20,  60 },
            /*Unk */ { 60,  60,  60,  40,  40, 220,  60,  60 },
            /*Verb*/ { 60, 120, 110, -80,-165,  60, 120, 120 },
            /*Pref*/ { 60,-130,-160, 320, 320, 120, -40, 200 }
        };
        if ((unsigned)prevKind < 8u && (unsigned)nextKind < 8u) {
            return kTrans[prevKind][nextKind];
        }
        return 60;
    }

    static bool IsPureKatakanaWord(const std::wstring& s) {
        if (s.empty()) return false;
        for (wchar_t c : s) {
            if (!((c >= 0x30A1 && c <= 0x30FA) || c == 0x30FC)) return false;
        }
        return true;
    }

    static bool HasLoanwordMarker(const std::wstring& s) {
        for (wchar_t c : s) {
            if (c == 0x30FC || c == L'ァ' || c == L'ィ' || c == L'ゥ' || c == L'ェ' || c == L'ォ' ||
                c == L'ャ' || c == L'ュ' || c == L'ョ' || c == L'ッ' || c == L'ヴ') {
                return true;
            }
        }
        return false;
    }

    static bool HasKanjiChar(const std::wstring& s) {
        for (wchar_t c : s) {
            if (c >= 0x4E00 && c <= 0x9FFF) return true;
        }
        return false;
    }

    static bool IsNaturalHiraganaWord(const std::wstring& s) {
        static const std::unordered_set<std::wstring> kNaturalHira = {
            L"これ", L"それ", L"あれ", L"どれ", L"この", L"その", L"あの", L"どの",
            L"ここ", L"そこ", L"あそこ", L"どこ", L"こと", L"もの", L"ため", L"とき",
            L"して", L"した", L"する", L"され", L"せず", L"です", L"ます", L"ない",
            L"ある", L"いる", L"なる", L"くる", L"きた", L"きて",
            L"よう", L"ように", L"ような", L"なく", L"なくて", L"なくても",
            L"でき", L"できる", L"できた", L"できない", L"ください",
            L"ありがとう", L"ありがとうございます", L"おはよう", L"おはようございます",
            L"よろしく", L"よろしくお願いします", L"すみません", L"ごめんなさい",
            L"から", L"まで", L"より", L"ので", L"のに", L"けど", L"けれど",
            L"だけ", L"しか", L"など", L"かも", L"って", L"でも", L"しかし",
            L"また", L"まだ", L"もう", L"とても", L"すごく", L"かなり", L"ちょっと",
            L"たぶん", L"きっと", L"やはり", L"やっぱり", L"もし", L"なぜ", L"どう",
            L"いつか", L"なのか", L"ようか", L"そうか", L"かな", L"かも", L"だろう",
            L"ことは", L"ことが", L"ことを", L"いいかな", L"これが", L"それが", L"あれが",
            L"これを", L"それを", L"これに", L"それに", L"これで", L"それで",
            L"あるから", L"ないから", L"いるから", L"するから", L"なるから", L"くるから",
            L"んだ", L"してんだ", L"そうなんだ", L"そうなん", L"そうなの", L"だいぶ",
            L"とか", L"やつ", L"しやすい", L"しにくい", L"んだけど", L"んだけどな",
            L"だけど", L"だけどな", L"んだよ", L"んだね", L"んだよね", L"んだけどね",
            L"っていう", L"かもしれない", L"ついてた", L"あったら", L"ほしい",
            L"わからん", L"わかん", L"という", L"そっか", L"どうだった", L"そうだし",
            L"できたもの", L"とかとの", L"した",
            L"ちゃんと", L"そろそろ", L"とりあえず", L"ちなみに", L"もちろん", L"なるほど",
            L"せっかく", L"わざわざ", L"いきなり", L"いろいろ", L"なかなか", L"みんな",
            L"かわいい", L"すごい", L"やばい", L"だから", L"なのに", L"けれども",
            L"つまり", L"たとえば", L"とにかく", L"むしろ", L"おそらく", L"ぜひ",
            L"まず", L"すぐ", L"もうすぐ", L"さっき", L"ずっと", L"もっと", L"やっと",
            L"しっかり", L"ゆっくり", L"はっきり", L"ぴったり", L"すっかり", L"びっくり",
            L"うっかり", L"だんだん", L"どんどん", L"ますます", L"いよいよ", L"わざと",
            L"あえて", L"せめて", L"はず", L"わけ", L"つもり", L"ところ", L"みたい",
            L"らしい", L"くらい", L"ぐらい", L"ほど", L"まま", L"ほう", L"べき",
            L"やめて", L"やめた", L"やめる", L"やめよう", L"やめておこう",
            L"うまく", L"うまくいかない", L"あれば", L"なければ", L"できれば", L"すれば",
            L"めちゃくちゃ", L"めっちゃ", L"あんまり", L"あまり", L"ほとんど", L"ぜんぜん", L"まったく",
            // pre.13 sim (1000-sentence virtual typing): function phrases that were forced to Katakana/ateji
            L"ごめん", L"ごめんね", L"してる", L"してるよ", L"してるね", L"してた", L"どこか", L"ですが",
            L"します", L"しました", L"しません", L"あります", L"ありました", L"ありません", L"ございます",
            L"いいな", L"いいね", L"いいよ", L"ほうが", L"ほうがいい", L"おめでとう", L"おめでとうございます",
            L"ひどい", L"おかしい", L"いらない", L"いけない", L"なんとか", L"ごろごろ", L"ついて"
        };
        return kNaturalHira.count(s) > 0;
    }

    static const std::unordered_map<std::wstring, std::wstring>& FrequentTopTable() {
        static const std::unordered_map<std::wstring, std::wstring> kFreqTop = {
            { L"きょう", L"今日" }, { L"あした", L"明日" }, { L"きのう", L"昨日" },
            { L"はやく", L"早く" }, { L"はやくして", L"早くして" }, { L"はやい", L"早い" }, { L"おそい", L"遅い" },
            { L"かける", L"かける" }, { L"いく", L"行く" }, { L"みる", L"見る" },
            { L"きく", L"聞く" }, { L"かく", L"書く" }, { L"よむ", L"読む" },
            { L"たべる", L"食べる" }, { L"のむ", L"飲む" }, { L"つかう", L"使う" },
            { L"つくる", L"作る" }, { L"なおす", L"直す" }, { L"おくる", L"送る" },
            { L"かえる", L"帰る" }, { L"おわる", L"終わる" }, { L"はじめる", L"始める" },
            { L"とじる", L"閉じる" }, { L"ひらく", L"開く" }, { L"わかる", L"分かる" },
            { L"おもう", L"思う" }, { L"しる", L"知る" }, { L"いう", L"言う" },
            { L"はなす", L"話す" }, { L"もつ", L"持つ" }, { L"とる", L"取る" },
            { L"だす", L"出す" }, { L"いれる", L"入れる" }, { L"でる", L"出る" },
            { L"はいる", L"入る" }, { L"まつ", L"待つ" }, { L"あう", L"会う" },
            { L"かう", L"買う" }, { L"さがす", L"探す" }, { L"みつける", L"見つける" },
            { L"おぼえる", L"覚える" }, { L"わすれる", L"忘れる" }, { L"かんがえる", L"考える" },
            { L"きめる", L"決める" }, { L"うごく", L"動く" }, { L"とまる", L"止まる" },
            { L"はしる", L"走る" }, { L"あるく", L"歩く" }, { L"わたし", L"私" },
            { L"たかい", L"高い" }, { L"やすい", L"安い" }, { L"おおきい", L"大きい" },
            { L"ちいさい", L"小さい" }, { L"ながい", L"長い" }, { L"みじかい", L"短い" },
            { L"あたらしい", L"新しい" }, { L"ふるい", L"古い" }, { L"わるい", L"悪い" },
            { L"ほんとう", L"本当" }, { L"だいじょうぶ", L"大丈夫" }, { L"おつかれ", L"お疲れ" },
            { L"かくにん", L"確認" }, { L"しゅうせい", L"修正" }, { L"ついか", L"追加" },
            { L"さくじょ", L"削除" }, { L"こうしん", L"更新" }, { L"せってい", L"設定" },
            { L"へんかん", L"変換" }, { L"ひょうじ", L"表示" }, { L"にゅうりょく", L"入力" },
            { L"ほぞん", L"保存" }, { L"じかん", L"時間" }, { L"もんだい", L"問題" },
            { L"かいけつ", L"解決" }, { L"たいおう", L"対応" }, { L"れんらく", L"連絡" },
            { L"ほうこく", L"報告" }, { L"そうだん", L"相談" }, { L"しつもん", L"質問" },
            { L"せつめい", L"説明" }, { L"りかい", L"理解" }, { L"よてい", L"予定" },
            { L"じゅんび", L"準備" }, { L"かんりょう", L"完了" }, { L"しゅうりょう", L"終了" },
            { L"かいし", L"開始" }, { L"へんこう", L"変更" }, { L"いどう", L"移動" },
            { L"せいど", L"精度" }, { L"りゅうこうご", L"流行語" }, { L"ねっとようご", L"ネット用語" },
            { L"よるごはん", L"夜ご飯" }, { L"あさごはん", L"朝ご飯" }, { L"ひるごはん", L"昼ご飯" },
            { L"たのしい", L"楽しい" }, { L"おもしろい", L"面白い" }, { L"うれしい", L"嬉しい" },
            { L"かなしい", L"悲しい" }, { L"おおい", L"多い" }, { L"すくない", L"少ない" },
            { L"こめ", L"米" }, { L"まる", L"丸" }, { L"ほし", L"星" }, { L"はし", L"橋" },
            { L"ふる", L"降る" }, { L"ふった", L"降った" }, { L"すいた", L"空いた" },
            { L"かわいた", L"渇いた" }, { L"ついた", L"着いた" }, { L"わたる", L"渡る" },
            { L"はいしん", L"配信" }, { L"ばんごはん", L"晩ご飯" }, { L"いってきます", L"行ってきます" },
            { L"きる", L"切る" }, { L"みがく", L"磨く" }, { L"はな", L"花" },
            { L"いち", L"一" }, { L"さん", L"さん" }, { L"はち", L"八" }, { L"きゅう", L"急" },
            { L"ろく", L"六" }, { L"なな", L"七" }, { L"ぜろ", L"ゼロ" },
            { L"あげて", L"上げて" }, { L"あげる", L"上げる" }, { L"かえて", L"変えて" },
            { L"つづけて", L"続けて" }, { L"つけて", L"付けて" }, { L"さいしん", L"最新" },
            { L"ちゅう", L"中" }, { L"ないよう", L"内容" }, { L"えんじん", L"エンジン" },
            { L"さぶ", L"サブ" }, { L"りゅうしつ", L"流出" }, { L"はけん", L"派遣" },
            { L"すてちゃった", L"捨てちゃった" }, { L"すてて", L"捨てて" }, { L"すてる", L"捨てる" },
            { L"けして", L"消して" }, { L"かんがえる", L"考える" }, { L"しごと", L"仕事" },
            { L"かいぎょう", L"改行" }, { L"ていじ", L"提示" },
            { L"えいご", L"英語" }, { L"にほんご", L"日本語" },
            { L"ちゅうごくご", L"中国語" }, { L"かんこくご", L"韓国語" },
            { L"いたい", L"痛い" }, { L"でた", L"出た" }, { L"たおれた", L"倒れた" }, { L"たおれる", L"倒れる" },
            { L"せき", L"席" }, { L"びる", L"ビル" }, { L"はくしゅ", L"拍手" },
            { L"やま", L"山" }, { L"こおり", L"氷" }, { L"あな", L"穴" },
            { L"こうほしゃ", L"候補者" }, { L"てき", L"敵" },
            { L"たいせつ", L"大切" }, { L"たいせつな", L"大切な" },
            { L"じゅうような", L"重要な" }, { L"ひつような", L"必要な" }, { L"かんたんな", L"簡単な" }
        };
        return kFreqTop;
    }

    // v1.2.10 (ADDY_TUNE curated1210, bits; 0 = as v1.2.9; needs the statistical model): corrections of the hand-made tables.
    //  1 a buzzword / net name whose reading is an everyday word (TrendingDict.h kEveryday1210)
    //  4 a name in Latin letters (Windows, Claude, WOWOW) typed alone is not replaced by its Katakana transliteration, nor a net
    //    name by pieces; LINE stays LINE in a sentence about messages
    //  8 始めてから, 始めていた are no 初めて; 会おう / 合おう; 〜で|あって
    // 16 clean romaji of an everyday phrase (tanega = 種が, panga = パンが) is not the English word of that spelling
    // 32 the Hiragana rows of v1.2.4 - 6 only where the result still reads as typed (幼馴染 -> 幼なじみ, not 幼なじ; 蒔絵, 濡れ衣,
    //    胡蝶蘭 stay)
    // 64 a word typed alone: odd spellings of the model (LoneWord1210)
    // 128 a word typed alone: more net names stay (らっだぁ, まいぜんシスターズ, 加藤純一; KeepsCuratedName1210, NameFits1210)
    // 256 a word typed alone: a place name or surname Addy's dictionary has stays before a common noun (岐阜 / 義父, 三宅 / 宮家;
    //    KeepsOwnWord1210)
    // 512 ゆうべ stays ゆうべ (昨夜 is typed さくや)
    bool _soloReplaced = false;
    bool CuratedOn(int bit) const { return _mappedStat.IsOpen() && (Tune(L"curated1210", 0x7fffffff) & bit) != 0; }

    static bool LookupFrequentTopOverride(const std::wstring& reading, std::wstring& outSurf) {
        if (AddyTrending::gEveryday1210 && reading == L"りゅうしつ") { outSurf = L"流失"; return true; }
        const auto& kFreqTop = FrequentTopTable();
        auto it = kFreqTop.find(reading);
        if (it != kFreqTop.end()) {
            outSurf = it->second;
            return true;
        }
        return false;
    }

    static const std::unordered_map<std::wstring, std::wstring>& FrequentPhraseTable() {
        static const std::unordered_map<std::wstring, std::wstring> kPhrases = {
            { L"かみをきる", L"髪を切る" }, { L"かみにかく", L"紙に書く" }, { L"かみをとかす", L"髪をとかす" },
            { L"しゃしんをとる", L"写真を撮る" }, { L"どうがをとる", L"動画を撮る" }, { L"めもをとる", L"メモを取る" },
            { L"きゅうけいをとる", L"休憩を取る" }, { L"れんらくをとる", L"連絡を取る" }, { L"よやくをとる", L"予約を取る" },
            { L"はをみがく", L"歯を磨く" }, { L"かおをあらう", L"顔を洗う" }, { L"てをあらう", L"手を洗う" },
            { L"てをはなす", L"手を離す" }, { L"てをはなした", L"手を離した" }, { L"てをつなぐ", L"手をつなぐ" },
            { L"えをかく", L"絵を描く" }, { L"えをかいた", L"絵を描いた" }, { L"めをとじる", L"目を閉じる" },
            { L"はしをわたる", L"橋を渡る" }, { L"はしでたべる", L"箸で食べる" }, { L"はしによる", L"端に寄る" },
            { L"あめがふる", L"雨が降る" }, { L"あめをなめる", L"飴を舐める" }, { L"ゆきがふる", L"雪が降る" },
            { L"おなかがすいた", L"お腹が空いた" }, { L"のどがかわいた", L"喉が渇いた" },
            { L"えきについた", L"駅に着いた" }, { L"いえについた", L"家に着いた" }, { L"おふろにはいる", L"お風呂に入る" },
            { L"しゃわーをあびる", L"シャワーを浴びる" }, { L"またあした", L"また明日" }, { L"またあしたね", L"また明日ね" },
            { L"いってきます", L"行ってきます" }, { L"いってらっしゃい", L"行ってらっしゃい" },
            { L"めんげんはいしん", L"メン限配信" }, { L"めがさめる", L"目が覚める" }, { L"めをあける", L"目を開ける" },
            { L"めがでる", L"芽が出る" }, { L"きがつく", L"気がつく" }, { L"きをつける", L"気を付ける" },
            { L"きをつかう", L"気を遣う" }, { L"ひをつける", L"火をつける" },
            { L"てがいたい", L"手が痛い" }, { L"はがいたい", L"歯が痛い" }, { L"いがいたい", L"胃が痛い" },
            { L"たいせつな", L"大切な" }, { L"じゅうような", L"重要な" }, { L"ひつような", L"必要な" },
            { L"きにする", L"気にする" }, { L"きにいる", L"気に入る" }, { L"きをきる", L"木を切る" },
            { L"くつをはく", L"靴を履く" }, { L"ふくをきる", L"服を着る" }, { L"めがねをかける", L"眼鏡をかける" },
            { L"かぎをしめる", L"鍵を閉める" }, { L"まどをあける", L"窓を開ける" }, { L"まどをしめる", L"窓を閉める" },
            { L"どあをしめる", L"ドアを閉める" }, { L"どあをあける", L"ドアを開ける" },
            { L"でんきをつける", L"電気をつける" }, { L"でんきをけす", L"電気を消す" },
            { L"おゆをわかす", L"お湯を沸かす" }, { L"ごはんをたく", L"ご飯を炊く" }, { L"さらをあらう", L"皿を洗う" },
            { L"かいものにいく", L"買い物に行く" }, { L"さんぽにいく", L"散歩に行く" },
            { L"ほんをかえす", L"本を返す" }, { L"ほんをよむ", L"本を読む" },
            { L"おかねをおろす", L"お金を下ろす" }, { L"おかねをはらう", L"お金を払う" }, { L"おかねがかかる", L"お金がかかる" },
            { L"じかんがかかる", L"時間がかかる" }, { L"じかんがない", L"時間がない" },
            { L"きっぷをかう", L"切符を買う" }, { L"でんしゃにのる", L"電車に乗る" }, { L"ばすにのる", L"バスに乗る" },
            { L"みちをきく", L"道を聞く" }, { L"なまえをよぶ", L"名前を呼ぶ" },
            { L"うそをつく", L"嘘をつく" }, { L"おれいをいう", L"お礼を言う" },
            { L"はなしをきく", L"話を聞く" }, { L"おんがくをきく", L"音楽を聴く" }, { L"きょくをきく", L"曲を聴く" },
            { L"ぴあのをひく", L"ピアノを弾く" }, { L"ぎたーをひく", L"ギターを弾く" },
            { L"こえをかける", L"声をかける" }, { L"でんわをかける", L"電話をかける" }, { L"めーるをおくる", L"メールを送る" },
            { L"かぜをひく", L"風邪を引く" }, { L"かぜをなおす", L"風邪を治す" }, { L"かぜがなおった", L"風邪が治った" },
            { L"びょうきをなおす", L"病気を治す" }, { L"けがをなおす", L"怪我を治す" },
            { L"くすりをのむ", L"薬を飲む" }, { L"みずをのむ", L"水を飲む" },
            { L"ねつをはかる", L"熱を測る" }, { L"けがをする", L"怪我をする" }, { L"まるをつける", L"丸をつける" },
            { L"もんだいをとく", L"問題を解く" }, { L"ごかいをとく", L"誤解を解く" },
            { L"えいがをみる", L"映画を観る" }, { L"びょういんでみる", L"病院で診る" },
            { L"いがいとおいしい", L"意外とおいしい" }, { L"それいがい", L"それ以外" },
            { L"あさおきる", L"朝起きる" }, { L"よるねる", L"夜寝る" },
            { L"しごとをする", L"仕事をする" }, { L"しごとがおわる", L"仕事が終わる" },
            { L"べんきょうをする", L"勉強をする" }, { L"うんどうをする", L"運動をする" },
            { L"りょうりをつくる", L"料理を作る" }, { L"そうじをする", L"掃除をする" }, { L"せんたくをする", L"洗濯をする" },
            { L"しようか", L"しようか" }, { L"みようか", L"見ようか" },
            { L"いこうか", L"行こうか" }, { L"かえろうか", L"帰ろうか" },
            { L"やろうか", L"やろうか" }, { L"たべようか", L"食べようか" },
            { L"するやつ", L"するやつ" }, { L"するやつを", L"するやつを" },
            { L"ことはできる", L"ことはできる" }, { L"おもうんだけどな", L"思うんだけどな" },
            { L"とかとの", L"とかとの" }, { L"してんだ", L"してんだ" },
            { L"そうなんだ", L"そうなんだ" }, { L"せいどをあげて", L"精度を上げて" },
            { L"せいどをあげる", L"精度を上げる" }, { L"すてちゃった", L"捨てちゃった" },
            { L"やっちゃった", L"やっちゃった" }, { L"わすれちゃった", L"忘れちゃった" },
            { L"たべちゃった", L"食べちゃった" }, { L"ねちゃった", L"寝ちゃった" },
            { L"やってみる", L"やってみる" }, { L"みてみる", L"見てみる" },
            { L"つかってみる", L"使ってみる" }, { L"つかいやすい", L"使いやすい" },
            { L"わかりやすい", L"分かりやすい" }, { L"みやすい", L"見やすい" },
            { L"やりにくい", L"やりにくい" }, { L"すごすぎる", L"すごすぎる" },
            { L"やばすぎる", L"やばすぎる" }, { L"たかすぎる", L"高すぎる" },
            { L"はやすぎる", L"早すぎる" }, { L"おもしろすぎる", L"面白すぎる" },
            { L"かもしれない", L"かもしれない" }, { L"かもしれません", L"かもしれません" },
            { L"だとおもいます", L"だと思います" },
            // High-frequency inflected verbs & adjectives (prevents awkward stem+aux splits in Viterbi!)
            { L"おいしかった", L"美味しかった" }, { L"たのしかった", L"楽しかった" },
            { L"うれしかった", L"嬉しかった" }, { L"かなしかった", L"悲しかった" },
            { L"おもしろかった", L"面白かった" }, { L"むずかしかった", L"難しかった" },
            { L"すごかった", L"すごかった" }, { L"はやかった", L"早かった" },
            { L"おそかった", L"遅かった" }, { L"たかかった", L"高かった" },
            { L"やすかった", L"安かった" }, { L"おおきかった", L"大きかった" },
            { L"ちいさかった", L"小さかった" }, { L"ながかった", L"長かった" },
            { L"みじかかった", L"短かった" }, { L"あたらしかった", L"新しかった" },
            { L"たべたい", L"食べたい" }, { L"のみたい", L"飲みたい" },
            { L"いきたい", L"行きたい" }, { L"ききたい", L"聞きたい" },
            { L"つかいたい", L"使いたい" }, { L"つくりたい", L"作りたい" },
            { L"かいたい", L"買いたい" }, { L"たべない", L"食べない" },
            { L"のまない", L"飲まない" }, { L"いかない", L"行かない" },
            { L"みない", L"見ない" }, { L"きかない", L"聞かない" },
            { L"つかわない", L"使わない" }, { L"つくらない", L"作らない" },
            { L"かわない", L"買わない" }, { L"いけなかった", L"行けなかった" },
            { L"できなかった", L"できなかった" }, { L"わからなかった", L"分からなかった" },
            { L"たべられた", L"食べられた" }, { L"つかえた", L"使えた" },
            { L"つくれた", L"作れた" }, { L"おぼえてる", L"覚えてる" },
            { L"わすれてた", L"忘れてた" }, { L"かんがえてる", L"考えてる" },
            { L"がんばって", L"頑張って" }, { L"がんばります", L"頑張ります" },
            { L"がんばった", L"頑張った" }, { L"がんばろう", L"頑張ろう" }
        };
        return kPhrases;
    }

    // Sorted key list of FrequentPhraseTable() for O(log N) common-prefix liveness checks (built once).
    static bool FrequentPhraseHasPrefix(std::wstring_view prefix) {
        static const std::vector<std::wstring> kSortedKeys = [] {
            std::vector<std::wstring> v;
            v.reserve(FrequentPhraseTable().size());
            for (const auto& kv : FrequentPhraseTable()) v.push_back(kv.first);
            std::sort(v.begin(), v.end());
            return v;
        }();
        auto it = std::lower_bound(kSortedKeys.begin(), kSortedKeys.end(), prefix,
            [](const std::wstring& k, std::wstring_view q) { return std::wstring_view(k) < q; });
        return it != kSortedKeys.end() && it->size() >= prefix.size() &&
               it->compare(0, prefix.size(), prefix.data(), prefix.size()) == 0;
    }

    // Longest key in FrequentTopTable() (lattice pruning must never cut below this length).
    static size_t FrequentTopMaxKeyLen() {
        static const size_t kMax = [] {
            size_t m = 0;
            for (const auto& kv : FrequentTopTable()) m = std::max(m, kv.first.size());
            return m;
        }();
        return kMax;
    }

    static bool LookupFrequentPhrase(const std::wstring& reading, std::wstring& outSurf) {
        const auto& kPhrases = FrequentPhraseTable();
        auto it = kPhrases.find(reading);
        if (it != kPhrases.end()) {
            outSurf = it->second;
            return true;
        }
        return false;
    }

    // Preceding-context homophone disambiguator (ATOK / Mozc style contextual ranking!)
    static bool LookupContextualHomophone(const std::wstring& prevSurface, const std::wstring& reading, std::wstring& outSurf) {
        if (prevSurface.empty() || reading.empty()) return false;
        // v1.2.0-pre.13: O(log N) gate — only readings that appear in the rule chain below can ever match,
        // so skip the ~70-branch string-compare chain for every other lattice substring.
        static constexpr std::wstring_view kCtxHomophoneReadings[] = {
            L"あう", L"あけた", L"あける", L"あげた", L"あげて", L"あげる", L"あたたかい", L"あたたかかった",
            L"あった", L"あつい", L"あつかった", L"いれた", L"いれる", L"うった", L"うって", L"うつ",
            L"うつった", L"うつる", L"うまい", L"うまれた", L"うまれる", L"おくった", L"おくる", L"おさめた",
            L"おさめる", L"おした", L"おす", L"かいた", L"かいて", L"かえした", L"かえす", L"かえた",
            L"かえる", L"かく", L"かけた", L"かける", L"かたい", L"かたかった", L"かわった", L"かわる",
            L"きいた", L"きいて", L"きく", L"きった", L"きて", L"きる", L"くむ", L"くんだ",
            L"こえた", L"こえる", L"さがした", L"さがす", L"さげた", L"さげて", L"さげる", L"さした",
            L"さす", L"さめた", L"さめる", L"しぼった", L"しぼる", L"しめた", L"しめる", L"すすめた",
            L"すすめる", L"せめた", L"せめる", L"そなえた", L"そなえる", L"たえた", L"たえる", L"たたかう",
            L"たたかった", L"たった", L"たつ", L"ついた", L"ついだ", L"つかう", L"つかった", L"つく",
            L"つくった", L"つくる", L"つぐ", L"つとめた", L"つとめる", L"つむ", L"つんだ", L"といた",
            L"とく", L"とけた", L"とける", L"とじた", L"とじる", L"とった", L"とって", L"とまった",
            L"とまる", L"とめた", L"とめる", L"とる", L"ないた", L"なおした", L"なおして", L"なおす",
            L"なおった", L"なおる", L"なく", L"のせた", L"のせる", L"のった", L"のばした", L"のばす",
            L"のびた", L"のびる", L"のぼった", L"のぼる", L"のむ", L"のる", L"のんだ", L"はいた",
            L"はかった", L"はかる", L"はく", L"はった", L"はなした", L"はなす", L"はやい", L"はやかった",
            L"はやく", L"はやくなった", L"はる", L"ひいた", L"ひいて", L"ひく", L"ひらいた", L"ひらく",
            L"ほった", L"ほる", L"まいた", L"まく", L"みた", L"みる", L"やさしい", L"やさしかった",
            L"やめた", L"やめる", L"わいた", L"わかれた", L"わかれる", L"わく",
        };
        if (!std::binary_search(std::begin(kCtxHomophoneReadings), std::end(kCtxHomophoneReadings), std::wstring_view(reading))) return false;
        auto endsWithAny = [&](std::initializer_list<const wchar_t*> suffixes) -> bool {
            for (const wchar_t* s : suffixes) {
                size_t slen = wcslen(s);
                if (prevSurface.size() >= slen &&
                    prevSurface.compare(prevSurface.size() - slen, slen, s) == 0) {
                    return true;
                }
            }
            return false;
        };

        if (reading == L"きく" || reading == L"きいた" || reading == L"きいて") {
            if (endsWithAny({ L"音楽を", L"曲を", L"歌を", L"ラジオを", L"CDを", L"ライブを" })) {
                outSurf = (reading == L"きく") ? L"聴く" : (reading == L"きいた" ? L"聴いた" : L"聴いて");
                return true;
            }
            if (endsWithAny({ L"話を", L"声を", L"質問を", L"意見を", L"道を", L"理由を" })) {
                outSurf = (reading == L"きく") ? L"聞く" : (reading == L"きいた" ? L"聞いた" : L"聞いて");
                return true;
            }
            if (endsWithAny({ L"薬が", L"ブレーキが", L"冷房が", L"エアコンが", L"ワサビが", L"スパイスが" })) {
                outSurf = (reading == L"きく") ? L"効く" : (reading == L"きいた" ? L"効いた" : L"効いて");
                return true;
            }
            if (endsWithAny({ L"気が", L"融通が", L"小回りが" })) {
                outSurf = (reading == L"きく") ? L"利く" : (reading == L"きいた" ? L"利いた" : L"利いて");
                return true;
            }
        } else if (reading == L"きる" || reading == L"きった" || reading == L"きて") {
            if (endsWithAny({ L"服を", L"シャツを", L"コートを", L"上着を", L"スーツを", L"着物を", L"パジャマを" })) {
                outSurf = (reading == L"きる") ? L"着る" : (reading == L"きった" ? L"着た" : L"着て");
                return true;
            }
            if (endsWithAny({ L"髪を", L"紙を", L"肉を", L"野菜を", L"木を", L"電話を", L"電源を" })) {
                outSurf = (reading == L"きる") ? L"切る" : (reading == L"きった" ? L"切った" : L"切って");
                return true;
            }
        } else if (reading == L"とる" || reading == L"とった" || reading == L"とって") {
            if (endsWithAny({ L"写真を", L"動画を", L"スクショを", L"映像を", L"映画を", L"カメラで" })) {
                outSurf = (reading == L"とる") ? L"撮る" : (reading == L"とった" ? L"撮った" : L"撮って");
                return true;
            }
            if (endsWithAny({ L"メモを", L"休憩を", L"連絡を", L"予約を", L"席を", L"休みを", L"バランスを", L"アンケートを" })) {
                outSurf = (reading == L"とる") ? L"取る" : (reading == L"とった" ? L"取った" : L"取って");
                return true;
            }
            if (endsWithAny({ L"栄養を", L"カロリーを", L"水分を", L"ビタミンを", L"塩分を" })) {
                outSurf = (reading == L"とる") ? L"摂る" : (reading == L"とった" ? L"摂った" : L"摂って");
                return true;
            }
            if (endsWithAny({ L"音声を", L"歌を", L"声を", L"ナレーションを" })) {
                outSurf = (reading == L"とる") ? L"録る" : (reading == L"とった" ? L"録った" : L"録って");
                return true;
            }
            if (endsWithAny({ L"人材を", L"新人を", L"多数決を" })) {
                outSurf = (reading == L"とる") ? L"採る" : (reading == L"とった" ? L"採った" : L"採って");
                return true;
            }
        } else if (reading == L"ひく" || reading == L"ひいた" || reading == L"ひいて") {
            if (endsWithAny({ L"ピアノを", L"ギターを", L"ベースを", L"バイオリンを", L"楽器を" })) {
                outSurf = (reading == L"ひく") ? L"弾く" : (reading == L"ひいた" ? L"弾いた" : L"弾いて");
                return true;
            }
            if (endsWithAny({ L"風邪を", L"辞書を", L"線を", L"くじを", L"カードを" })) {
                outSurf = (reading == L"ひく") ? L"引く" : (reading == L"ひいた" ? L"引いた" : L"引いて");
                return true;
            }
        } else if (reading == L"はく" || reading == L"はいた") {
            if (endsWithAny({ L"靴を", L"ズボンを", L"スカートを", L"靴下を", L"スリッパを" })) {
                outSurf = (reading == L"はく") ? L"履く" : L"履いた";
                return true;
            }
        } else if (reading == L"みる" || reading == L"みた") {
            if (endsWithAny({ L"病院で", L"医者に", L"先生に", L"患者を" })) {
                outSurf = (reading == L"みる") ? L"診る" : L"診た";
                return true;
            }
            if (endsWithAny({ L"映画を", L"ライブを", L"試合を", L"舞台を", L"芝居を" })) {
                outSurf = (reading == L"みる") ? L"観る" : L"観た";
                return true;
            }
            if (endsWithAny({ L"画面を", L"資料を", L"メールを", L"動画を", L"空を" })) {
                outSurf = (reading == L"みる") ? L"見る" : L"見た";
                return true;
            }
        } else if (reading == L"のる" || reading == L"のった") {
            if (endsWithAny({ L"電車に", L"バスに", L"車に", L"飛行機に", L"自転車に" })) {
                outSurf = (reading == L"のる") ? L"乗る" : L"乗った";
                return true;
            }
            if (endsWithAny({ L"記事に", L"ニュースに", L"雑誌に", L"新聞に", L"教科書に", L"リストに" })) {
                outSurf = (reading == L"のる") ? L"載る" : L"載った";
                return true;
            }
        } else if (reading == L"しめる" || reading == L"しめた") {
            if (endsWithAny({ L"鍵を", L"ドアを", L"窓を", L"店を" })) {
                outSurf = (reading == L"しめる") ? L"閉める" : L"閉めた";
                return true;
            }
            if (endsWithAny({ L"ベルトを", L"ネクタイを", L"紐を", L"気を" })) {
                outSurf = (reading == L"しめる") ? L"締める" : L"締めた";
                return true;
            }
        } else if (reading == L"とく" || reading == L"といた") {
            if (endsWithAny({ L"問題を", L"謎を", L"パズルを", L"誤解を", L"方程式を" })) {
                outSurf = (reading == L"とく") ? L"解く" : L"解いた";
                return true;
            }
        } else if (reading == L"のむ" || reading == L"のんだ") {
            if (endsWithAny({ L"水を", L"お茶を", L"コーヒーを", L"薬を", L"お酒を" })) {
                outSurf = (reading == L"のむ") ? L"飲む" : L"飲んだ";
                return true;
            }
        } else if (reading == L"あう" || reading == L"あった") {
            if (endsWithAny({ L"友達に", L"友人に", L"人に", L"先生に", L"彼に", L"彼女に" })) {
                outSurf = (reading == L"あう") ? L"会う" : L"会った";
                return true;
            }
            if (endsWithAny({ L"服が", L"サイズが", L"条件が", L"意見が", L"色が", L"予定が" })) {
                outSurf = (reading == L"あう") ? L"合う" : L"合った";
                return true;
            }
            if (endsWithAny({ L"事故に", L"被害に", L"災難に" })) {
                outSurf = (reading == L"あう") ? L"遭う" : L"遭った";
                return true;
            }
        } else if (reading == L"かえる" || reading == L"かえた") {
            if (endsWithAny({ L"家に", L"自宅に", L"実家に", L"日本に", L"地元に" })) {
                outSurf = (reading == L"かえる") ? L"帰る" : L"帰った";
                return true;
            }
            if (endsWithAny({ L"色を", L"設定を", L"予定を", L"名前を", L"方針を", L"デザインを", L"UIを" })) {
                outSurf = (reading == L"かえる") ? L"変える" : L"変えた";
                return true;
            }
            if (endsWithAny({ L"お金を", L"円を", L"ドルを", L"ポイントを" })) {
                outSurf = (reading == L"かえる") ? L"換える" : L"換えた";
                return true;
            }
            if (endsWithAny({ L"席を", L"電池を", L"タイヤを", L"メンバーを" })) {
                outSurf = (reading == L"かえる") ? L"替える" : L"替えた";
                return true;
            }
        } else if (reading == L"なおす" || reading == L"なおした" || reading == L"なおして") {
            if (endsWithAny({ L"病気を", L"風邪を", L"怪我を", L"傷を", L"痛みを" })) {
                outSurf = (reading == L"なおす") ? L"治す" : (reading == L"なおした" ? L"治した" : L"治して");
                return true;
            }
            if (endsWithAny({ L"バグを", L"間違いを", L"エラーを", L"コードを", L"変換を", L"姿勢を", L"癖を" })) {
                outSurf = (reading == L"なおす") ? L"直す" : (reading == L"なおした" ? L"直した" : L"直して");
                return true;
            }
        } else if (reading == L"はかる" || reading == L"はかった") {
            if (endsWithAny({ L"時間を", L"熱を", L"体温を", L"身長を", L"距離を", L"速度を" })) {
                outSurf = (reading == L"はかる") ? L"測る" : L"測った";
                return true;
            }
            if (endsWithAny({ L"解決を", L"効率化を", L"改善を", L"連携を", L"合理化を" })) {
                outSurf = (reading == L"はかる") ? L"図る" : L"図った";
                return true;
            }
        } else if (reading == L"のびる" || reading == L"のびた") {
            if (endsWithAny({ L"締切が", L"締め切りが", L"予定が", L"会議が", L"期限が", L"出発が" })) {
                outSurf = (reading == L"のびる") ? L"延びる" : L"延びた";
                return true;
            }
            if (endsWithAny({ L"背が", L"髪が", L"売上が", L"再生数が", L"登録者が", L"成績が", L"精度が" })) {
                outSurf = (reading == L"のびる") ? L"伸びる" : L"伸びた";
                return true;
            }
        } else if (reading == L"すすめる" || reading == L"すすめた") {
            if (endsWithAny({ L"仕事を", L"計画を", L"作業を", L"開発を", L"話を", L"準備を" })) {
                outSurf = (reading == L"すすめる") ? L"進める" : L"進めた";
                return true;
            }
            if (endsWithAny({ L"本を", L"映画を", L"動画を", L"店を", L"商品を" })) {
                outSurf = (reading == L"すすめる") ? L"勧める" : L"勧めた";
                return true;
            }
        } else if (reading == L"おさめる" || reading == L"おさめた") {
            if (endsWithAny({ L"税金を", L"学費を", L"会費を" })) {
                outSurf = (reading == L"おさめる") ? L"納める" : L"納めた";
                return true;
            }
            if (endsWithAny({ L"成功を", L"成果を", L"結果を", L"勝利を" })) {
                outSurf = (reading == L"おさめる") ? L"収める" : L"収めた";
                return true;
            }
            if (endsWithAny({ L"怒りを", L"感情を", L"痛みを" })) {
                outSurf = (reading == L"おさめる") ? L"抑える" : L"抑えた";
                return true;
            }
        } else if (reading == L"つとめる" || reading == L"つとめた") {
            if (endsWithAny({ L"会社に", L"銀行に", L"学校に", L"役所に" })) {
                outSurf = (reading == L"つとめる") ? L"勤める" : L"勤めた";
                return true;
            }
            if (endsWithAny({ L"主役を", L"司会を", L"議長を", L"リーダーを", L"幹事を" })) {
                outSurf = (reading == L"つとめる") ? L"務める" : L"務めた";
                return true;
            }
        } else if (reading == L"かく" || reading == L"かいた" || reading == L"かいて") {
            if (endsWithAny({ L"絵を", L"イラストを", L"地図を", L"似顔絵を", L"漫画を", L"風景を" })) {
                outSurf = (reading == L"かく") ? L"描く" : (reading == L"かいた" ? L"描いた" : L"描いて");
                return true;
            }
            if (endsWithAny({ L"メールを", L"手紙を", L"コードを", L"記事を", L"小説を", L"メモを", L"レポートを" })) {
                outSurf = (reading == L"かく") ? L"書く" : (reading == L"かいた" ? L"書いた" : L"書いて");
                return true;
            }
            if (endsWithAny({ L"汗を", L"恥を", L"いびきを" })) {
                outSurf = (reading == L"かく") ? L"かく" : (reading == L"かいた" ? L"かいた" : L"かいて");
                return true;
            }
        } else if (reading == L"うつ" || reading == L"うった" || reading == L"うって") {
            if (endsWithAny({ L"銃を", L"的を", L"敵を", L"弾を", L"ピストルを" })) {
                outSurf = (reading == L"うつ") ? L"撃つ" : (reading == L"うった" ? L"撃った" : L"撃って");
                return true;
            }
            if (endsWithAny({ L"ボールを", L"ホームランを", L"心を", L"胸を", L"手を", L"文字を" })) {
                outSurf = (reading == L"うつ") ? L"打つ" : (reading == L"うった" ? L"打った" : L"打って");
                return true;
            }
        } else if (reading == L"つくる" || reading == L"つくった") {
            if (endsWithAny({ L"建物を", L"道路を", L"船を", L"庭を", L"組織を" })) {
                outSurf = (reading == L"つくる") ? L"造る" : L"造った";
                return true;
            }
            if (endsWithAny({ L"作品を", L"音楽を", L"歴史を", L"世界を", L"未来を" })) {
                outSurf = (reading == L"つくる") ? L"創る" : L"創った";
                return true;
            }
            if (endsWithAny({ L"料理を", L"アプリを", L"サイトを", L"資料を", L"予定を", L"ご飯を" })) {
                outSurf = (reading == L"つくる") ? L"作る" : L"作った";
                return true;
            }
        } else if (reading == L"とめる" || reading == L"とめた") {
            if (endsWithAny({ L"ホテルに", L"家に", L"友達を", L"客を" })) {
                outSurf = (reading == L"とめる") ? L"泊める" : L"泊めた";
                return true;
            }
            if (endsWithAny({ L"ボタンを", L"クリップで", L"ピンで", L"心に", L"目に" })) {
                outSurf = (reading == L"とめる") ? L"留める" : L"留めた";
                return true;
            }
            if (endsWithAny({ L"車を", L"動画を", L"音楽を", L"処理を", L"タイマーを", L"時間を" })) {
                outSurf = (reading == L"とめる") ? L"止める" : L"止めた";
                return true;
            }
        } else if (reading == L"うつる" || reading == L"うつった") {
            if (endsWithAny({ L"写真に", L"画面に", L"鏡に", L"カメラに", L"テレビに" })) {
                outSurf = (reading == L"うつる") ? L"映る" : L"映った";
                return true;
            }
            if (endsWithAny({ L"別の場所へ", L"新しい環境へ", L"次の話題に", L"東京に", L"次のステップへ" })) {
                outSurf = (reading == L"うつる") ? L"移る" : L"移った";
                return true;
            }
        } else if (reading == L"はなす" || reading == L"はなした") {
            if (endsWithAny({ L"手を", L"距離を", L"目を", L"席を" })) {
                outSurf = (reading == L"はなす") ? L"離す" : L"離した";
                return true;
            }
            if (endsWithAny({ L"英語を", L"日本語を", L"友達と", L"詳しく" })) {
                outSurf = (reading == L"はなす") ? L"話す" : L"話した";
                return true;
            }
        } else if (reading == L"いれる" || reading == L"いれた") {
            if (endsWithAny({ L"コーヒーを", L"お茶を", L"紅茶を", L"日本茶を" })) {
                outSurf = (reading == L"いれる") ? L"淹れる" : L"淹れた";
                return true;
            }
            if (endsWithAny({ L"データを", L"電源を", L"アプリを", L"水を", L"力を" })) {
                outSurf = (reading == L"いれる") ? L"入れる" : L"入れた";
                return true;
            }
        } else if (reading == L"あげる" || reading == L"あげた" || reading == L"あげて") {
            if (endsWithAny({ L"精度を", L"レベルを", L"音量を", L"給料を", L"手を", L"動画を", L"速度を" })) {
                outSurf = (reading == L"あげる") ? L"上げる" : (reading == L"あげた" ? L"上げた" : L"上げて");
                return true;
            }
        } else if (reading == L"さげる" || reading == L"さげた" || reading == L"さげて") {
            if (endsWithAny({ L"音量を", L"価格を", L"頭を", L"ハードルを", L"温度を" })) {
                outSurf = (reading == L"さげる") ? L"下げる" : (reading == L"さげた" ? L"下げた" : L"下げて");
                return true;
            }
        } else if (reading == L"ひらく" || reading == L"ひらいた") {
            if (endsWithAny({ L"ファイルを", L"アプリを", L"ページを", L"ドアを", L"会議を", L"設定を" })) {
                outSurf = (reading == L"ひらく") ? L"開く" : L"開いた";
                return true;
            }
        } else if (reading == L"とじる" || reading == L"とじた") {
            if (endsWithAny({ L"ファイルを", L"タブを", L"ウィンドウを", L"目を", L"本を" })) {
                outSurf = (reading == L"とじる") ? L"閉じる" : L"閉じた";
                return true;
            }
        } else if (reading == L"あける" || reading == L"あけた") {
            if (endsWithAny({ L"席を", L"時間を", L"間隔を", L"スペースを", L"穴を" })) {
                outSurf = (reading == L"あける") ? L"空ける" : L"空けた";
                return true;
            }
            if (endsWithAny({ L"夜が", L"年が", L"梅雨が" })) {
                outSurf = (reading == L"あける") ? L"明ける" : L"明けた";
                return true;
            }
            if (endsWithAny({ L"ドアを", L"窓を", L"蓋を", L"口を", L"目を", L"箱を" })) {
                outSurf = (reading == L"あける") ? L"開ける" : L"開けた";
                return true;
            }
        } else if (reading == L"たつ" || reading == L"たった") {
            if (endsWithAny({ L"時間が", L"1年が", L"3年が", L"10分が", L"月日が" })) {
                outSurf = (reading == L"たつ") ? L"経つ" : L"経った";
                return true;
            }
            if (endsWithAny({ L"ビルが", L"家が", L"マンションが", L"建物が" })) {
                outSurf = (reading == L"たつ") ? L"建つ" : L"建った";
                return true;
            }
            if (endsWithAny({ L"席を", L"前に", L"舞台に", L"ステージに", L"先頭に" })) {
                outSurf = (reading == L"たつ") ? L"立つ" : L"立った";
                return true;
            }
            if (endsWithAny({ L"連絡を", L"関係を", L"退路を", L"縁を" })) {
                outSurf = (reading == L"たつ") ? L"断つ" : L"断った";
                return true;
            }
        } else if (reading == L"つかう" || reading == L"つかった") {
            if (endsWithAny({ L"気を", L"心を", L"神経を" })) {
                outSurf = (reading == L"つかう") ? L"遣う" : L"遣った";
                return true;
            }
        } else if (reading == L"おくる" || reading == L"おくった") {
            if (endsWithAny({ L"拍手を", L"エールを", L"賞を", L"花束を", L"感謝を" })) {
                outSurf = (reading == L"おくる") ? L"贈る" : L"贈った";
                return true;
            }
            if (endsWithAny({ L"メールを", L"荷物を", L"写真を", L"データを", L"メッセージを" })) {
                outSurf = (reading == L"おくる") ? L"送る" : L"送った";
                return true;
            }
        } else if (reading == L"つく" || reading == L"ついた") {
            if (endsWithAny({ L"駅に", L"家に", L"空港に", L"会社に", L"ホテルに", L"結論に" })) {
                outSurf = (reading == L"つく") ? L"着く" : L"着いた";
                return true;
            }
            if (endsWithAny({ L"仕事に", L"職に", L"席に", L"任に" })) {
                outSurf = (reading == L"つく") ? L"就く" : L"就いた";
                return true;
            }
        } else if (reading == L"なおる" || reading == L"なおった") {
            if (endsWithAny({ L"病気が", L"風邪が", L"怪我が", L"傷が", L"痛みが", L"熱が" })) {
                outSurf = (reading == L"なおる") ? L"治る" : L"治った";
                return true;
            }
            if (endsWithAny({ L"バグが", L"不具合が", L"エラーが", L"故障が", L"機嫌が", L"癖が" })) {
                outSurf = (reading == L"なおる") ? L"直る" : L"直った";
                return true;
            }
        } else if (reading == L"はやい" || reading == L"はやかった" || reading == L"はやく" || reading == L"はやくなった") {
            if (endsWithAny({ L"スピードが", L"速度が", L"処理が", L"動作が", L"回線が", L"通信が", L"足が", L"車が", L"変換が", L"進歩は", L"進歩が", L"成長が" })) {
                outSurf = (reading == L"はやい") ? L"速い" : (reading == L"はやかった" ? L"速かった" : (reading == L"はやく" ? L"速く" : L"速くなった"));
                return true;
            }
            if (endsWithAny({ L"朝が", L"時間が", L"対応が", L"返信が", L"時期が", L"決断が" })) {
                outSurf = (reading == L"はやい") ? L"早い" : (reading == L"はやかった" ? L"早かった" : (reading == L"はやく" ? L"早く" : L"早くなった"));
                return true;
            }
        } else if (reading == L"あつい" || reading == L"あつかった") {
            if (endsWithAny({ L"夏が", L"気温が", L"部屋が", L"外が", L"天気が", L"日差しが" })) {
                outSurf = (reading == L"あつい") ? L"暑い" : L"暑かった";
                return true;
            }
            if (endsWithAny({ L"お湯が", L"コーヒーが", L"お茶が", L"スープが", L"気持ちが", L"思いが", L"議論が" })) {
                outSurf = (reading == L"あつい") ? L"熱い" : L"熱かった";
                return true;
            }
            if (endsWithAny({ L"本が", L"壁が", L"雲が", L"皮が", L"信頼が", L"層が" })) {
                outSurf = (reading == L"あつい") ? L"厚い" : L"厚かった";
                return true;
            }
        } else if (reading == L"あたたかい" || reading == L"あたたかかった") {
            if (endsWithAny({ L"天気が", L"春が", L"気候が", L"日が", L"部屋が", L"気温が" })) {
                outSurf = (reading == L"あたたかい") ? L"暖かい" : L"暖かかった";
                return true;
            }
            if (endsWithAny({ L"スープが", L"ご飯が", L"料理が", L"お茶が", L"言葉が", L"心が", L"家庭が" })) {
                outSurf = (reading == L"あたたかい") ? L"温かい" : L"温かかった";
                return true;
            }
        } else if (reading == L"かたい" || reading == L"かたかった") {
            if (endsWithAny({ L"頭が", L"石が", L"表情が", L"パンが", L"肉が", L"地面が" })) {
                outSurf = (reading == L"かたい") ? L"硬い" : L"硬かった";
                return true;
            }
            if (endsWithAny({ L"守りが", L"仕事が", L"人柄が", L"文章が" })) {
                outSurf = (reading == L"かたい") ? L"堅い" : L"堅かった";
                return true;
            }
            if (endsWithAny({ L"約束が", L"決意が", L"絆が", L"団結が", L"意志が" })) {
                outSurf = (reading == L"かたい") ? L"固い" : L"固かった";
                return true;
            }
        } else if (reading == L"やさしい" || reading == L"やさしかった") {
            if (endsWithAny({ L"問題が", L"テストが", L"試験が", L"内容が", L"説明が" })) {
                outSurf = (reading == L"やさしい") ? L"易しい" : L"易しかった";
                return true;
            }
            if (endsWithAny({ L"人が", L"先生が", L"友達が", L"言葉が", L"声が", L"笑顔が" })) {
                outSurf = (reading == L"やさしい") ? L"優しい" : L"優しかった";
                return true;
            }
        } else if (reading == L"かわる" || reading == L"かわった") {
            if (endsWithAny({ L"担当が", L"社長が", L"リーダーが", L"選手が", L"世代が" })) {
                outSurf = (reading == L"かわる") ? L"代わる" : L"代わった";
                return true;
            }
            if (endsWithAny({ L"画面が", L"場面が", L"信号が", L"席が" })) {
                outSurf = (reading == L"かわる") ? L"替わる" : L"替わった";
                return true;
            }
            if (endsWithAny({ L"季節が", L"予定が", L"時代が", L"世界が", L"状況が", L"設定が" })) {
                outSurf = (reading == L"かわる") ? L"変わる" : L"変わった";
                return true;
            }
        } else if (reading == L"さがす" || reading == L"さがした") {
            if (endsWithAny({ L"犯人を", L"行方を", L"迷子を", L"証拠を" })) {
                outSurf = (reading == L"さがす") ? L"捜す" : L"捜した";
                return true;
            }
            if (endsWithAny({ L"仕事を", L"お店を", L"原因を", L"方法を", L"答えを", L"部屋を" })) {
                outSurf = (reading == L"さがす") ? L"探す" : L"探した";
                return true;
            }
        } else if (reading == L"こえる" || reading == L"こえた") {
            if (endsWithAny({ L"山を", L"国境を", L"海を", L"壁を", L"年を", L"冬を", L"峠を" })) {
                outSurf = (reading == L"こえる") ? L"越える" : L"越えた";
                return true;
            }
            if (endsWithAny({ L"限界を", L"予算を", L"基準を", L"予想を", L"上限を", L"記録を", L"100万を" })) {
                outSurf = (reading == L"こえる") ? L"超える" : L"超えた";
                return true;
            }
        } else if (reading == L"のせる" || reading == L"のせた") {
            if (endsWithAny({ L"記事に", L"ブログに", L"SNSに", L"ニュースに", L"雑誌に", L"写真に", L"サイトに" })) {
                outSurf = (reading == L"のせる") ? L"載せる" : L"載せた";
                return true;
            }
            if (endsWithAny({ L"車に", L"皿に", L"棚に", L"手に", L"波に" })) {
                outSurf = (reading == L"のせる") ? L"乗せる" : L"乗せた";
                return true;
            }
        } else if (reading == L"やめる" || reading == L"やめた") {
            if (endsWithAny({ L"会社を", L"仕事を", L"バイトを", L"部活を", L"学校を", L"職を" })) {
                outSurf = (reading == L"やめる") ? L"辞める" : L"辞めた";
                return true;
            }
        } else if (reading == L"かえす" || reading == L"かえした") {
            if (endsWithAny({ L"家に", L"自宅に", L"実家に", L"国に" })) {
                outSurf = (reading == L"かえす") ? L"帰す" : L"帰した";
                return true;
            }
            if (endsWithAny({ L"本を", L"お金を", L"返事を", L"返信を", L"メールを", L"恩を" })) {
                outSurf = (reading == L"かえす") ? L"返す" : L"返した";
                return true;
            }
        } else if (reading == L"わく" || reading == L"わいた") {
            if (endsWithAny({ L"湯が", L"お湯が", L"水が" })) {
                outSurf = (reading == L"わく") ? L"沸く" : L"沸いた";
                return true;
            }
            if (endsWithAny({ L"温泉が", L"興味が", L"疑問が", L"意欲が", L"アイデアが" })) {
                outSurf = (reading == L"わく") ? L"湧く" : L"湧いた";
                return true;
            }
        } else if (reading == L"うまい") {
            if (endsWithAny({ L"絵が", L"歌が", L"字が", L"料理が", L"話が", L"説明が" })) {
                outSurf = L"上手い";
                return true;
            }
        } else if (reading == L"とける" || reading == L"とけた") {
            if (endsWithAny({ L"氷が", L"雪が", L"バターが", L"チョコが", L"砂糖が", L"塩が" })) {
                outSurf = (reading == L"とける") ? L"溶ける" : L"溶けた";
                return true;
            }
            if (endsWithAny({ L"問題が", L"謎が", L"誤解が", L"パズルが", L"紐が", L"魔法が" })) {
                outSurf = (reading == L"とける") ? L"解ける" : L"解けた";
                return true;
            }
        } else if (reading == L"とまる" || reading == L"とまった") {
            if (endsWithAny({ L"ホテルに", L"旅館に", L"友達の家に", L"実家に", L"宿に" })) {
                outSurf = (reading == L"とまる") ? L"泊まる" : L"泊まった";
                return true;
            }
            if (endsWithAny({ L"目に", L"記憶に", L"心に", L"国内に" })) {
                outSurf = (reading == L"とまる") ? L"留まる" : L"留まった";
                return true;
            }
            if (endsWithAny({ L"電車が", L"車が", L"時計が", L"処理が", L"雨が", L"息が" })) {
                outSurf = (reading == L"とまる") ? L"止まる" : L"止まった";
                return true;
            }
        } else if (reading == L"はる" || reading == L"はった") {
            if (endsWithAny({ L"シールを", L"ポスターを", L"切手を", L"絆創膏を", L"リンクを", L"URLを", L"画像を" })) {
                outSurf = (reading == L"はる") ? L"貼る" : L"貼った";
                return true;
            }
            if (endsWithAny({ L"テントを", L"網を", L"水を", L"胸を", L"意地を", L"気を" })) {
                outSurf = (reading == L"はる") ? L"張る" : L"張った";
                return true;
            }
        } else if (reading == L"のばす" || reading == L"のばした") {
            if (endsWithAny({ L"締切を", L"期限を", L"予定を", L"日程を", L"出発を", L"返事を" })) {
                outSurf = (reading == L"のばす") ? L"延ばす" : L"延ばした";
                return true;
            }
            if (endsWithAny({ L"手を", L"足を", L"髪を", L"背筋を", L"実力を", L"売上を", L"精度を" })) {
                outSurf = (reading == L"のばす") ? L"伸ばす" : L"伸ばした";
                return true;
            }
        } else if (reading == L"さめる" || reading == L"さめた") {
            if (endsWithAny({ L"目が", L"夢が", L"酔いが", L"迷いが" })) {
                outSurf = (reading == L"さめる") ? L"覚める" : L"覚めた";
                return true;
            }
            if (endsWithAny({ L"料理が", L"ご飯が", L"コーヒーが", L"スープが", L"お湯が", L"熱が" })) {
                outSurf = (reading == L"さめる") ? L"冷める" : L"冷めた";
                return true;
            }
        } else if (reading == L"なく" || reading == L"ないた") {
            if (endsWithAny({ L"鳥が", L"犬が", L"猫が", L"虫が", L"セミが", L"カラスが" })) {
                outSurf = (reading == L"なく") ? L"鳴く" : L"鳴いた";
                return true;
            }
            if (endsWithAny({ L"赤ちゃんが", L"子供が", L"感動して", L"嬉しくて", L"悲しくて" })) {
                outSurf = (reading == L"なく") ? L"泣く" : L"泣いた";
                return true;
            }
        } else if (reading == L"かける" || reading == L"かけた") {
            if (endsWithAny({ L"橋を", L"はしごを", L"虹を" })) {
                outSurf = (reading == L"かける") ? L"架ける" : L"架けた";
                return true;
            }
            if (endsWithAny({ L"命を", L"誇りを", L"優勝を", L"すべてを" })) {
                outSurf = (reading == L"かける") ? L"懸ける" : L"懸けた";
                return true;
            }
        } else if (reading == L"さす" || reading == L"さした") {
            if (endsWithAny({ L"傘を", L"目薬を", L"油を", L"光が", L"日が" })) {
                outSurf = (reading == L"さす") ? L"差す" : L"差した";
                return true;
            }
            if (endsWithAny({ L"指を", L"道を", L"方向を", L"将棋を" })) {
                outSurf = (reading == L"さす") ? L"指す" : L"指した";
                return true;
            }
            if (endsWithAny({ L"針を", L"蚊が", L"蜂が", L"ナイフで" })) {
                outSurf = (reading == L"さす") ? L"刺す" : L"刺した";
                return true;
            }
        } else if (reading == L"ほる" || reading == L"ほった") {
            if (endsWithAny({ L"木を", L"石を", L"彫刻を", L"名前を", L"ハンコを" })) {
                outSurf = (reading == L"ほる") ? L"彫る" : L"彫った";
                return true;
            }
            if (endsWithAny({ L"穴を", L"土を", L"地面を", L"トンネルを", L"井戸を" })) {
                outSurf = (reading == L"ほる") ? L"掘る" : L"掘った";
                return true;
            }
        } else if (reading == L"わかれる" || reading == L"わかれた") {
            if (endsWithAny({ L"友達と", L"恋人と", L"彼と", L"彼女と", L"家族と" })) {
                outSurf = (reading == L"わかれる") ? L"別れる" : L"別れた";
                return true;
            }
            if (endsWithAny({ L"道が", L"意見が", L"グループに", L"チームに", L"二つに" })) {
                outSurf = (reading == L"わかれる") ? L"分かれる" : L"分かれた";
                return true;
            }
        } else if (reading == L"うまれる" || reading == L"うまれた") {
            if (endsWithAny({ L"子供が", L"赤ちゃんが", L"卵が", L"子犬が" })) {
                outSurf = (reading == L"うまれる") ? L"産まれる" : L"産まれた";
                return true;
            }
            if (endsWithAny({ L"アイデアが", L"価値が", L"作品が", L"希望が", L"差が" })) {
                outSurf = (reading == L"うまれる") ? L"生まれる" : L"生まれた";
                return true;
            }
        } else if (reading == L"おす" || reading == L"おした") {
            if (endsWithAny({ L"候補者を", L"アイドルを", L"キャラを", L"友達に", L"みんなに" })) {
                outSurf = (reading == L"おす") ? L"推す" : L"推した";
                return true;
            }
            if (endsWithAny({ L"ボタンを", L"スイッチを", L"ハンコを", L"背中を", L"ドアを" })) {
                outSurf = (reading == L"おす") ? L"押す" : L"押した";
                return true;
            }
        } else if (reading == L"くむ" || reading == L"くんだ") {
            if (endsWithAny({ L"水を", L"気持ちを", L"意図を", L"事情を" })) {
                outSurf = (reading == L"くむ") ? L"汲む" : L"汲んだ";
                return true;
            }
            if (endsWithAny({ L"予定を", L"コードを", L"チームを", L"腕を", L"プログラムを" })) {
                outSurf = (reading == L"くむ") ? L"組む" : L"組んだ";
                return true;
            }
        } else if (reading == L"しぼる" || reading == L"しぼった") {
            if (endsWithAny({ L"牛乳を", L"果汁を", L"レモンを", L"オレンジを" })) {
                outSurf = (reading == L"しぼる") ? L"搾る" : L"搾った";
                return true;
            }
            if (endsWithAny({ L"タオルを", L"候補を", L"条件を", L"音量を", L"知恵を" })) {
                outSurf = (reading == L"しぼる") ? L"絞る" : L"絞った";
                return true;
            }
        } else if (reading == L"せめる" || reading == L"せめた") {
            if (endsWithAny({ L"敵を", L"ゴールを", L"城を", L"相手陣地を" })) {
                outSurf = (reading == L"せめる") ? L"攻める" : L"攻めた";
                return true;
            }
            if (endsWithAny({ L"自分を", L"相手を", L"ミスを", L"失敗を", L"責任を" })) {
                outSurf = (reading == L"せめる") ? L"責める" : L"責めた";
                return true;
            }
        } else if (reading == L"そなえる" || reading == L"そなえた") {
            if (endsWithAny({ L"花を", L"線香を", L"お供えを", L"墓前に" })) {
                outSurf = (reading == L"そなえる") ? L"供える" : L"供えた";
                return true;
            }
            if (endsWithAny({ L"災害に", L"地震に", L"将来に", L"万が一に", L"試験に" })) {
                outSurf = (reading == L"そなえる") ? L"備える" : L"備えた";
                return true;
            }
        } else if (reading == L"たえる" || reading == L"たえた") {
            if (endsWithAny({ L"連絡が", L"人気が", L"息が", L"客足が" })) {
                outSurf = (reading == L"たえる") ? L"絶える" : L"絶えた";
                return true;
            }
            if (endsWithAny({ L"痛みに", L"寒さに", L"暑さに", L"プレッシャーに", L"批判に" })) {
                outSurf = (reading == L"たえる") ? L"耐える" : L"耐えた";
                return true;
            }
        } else if (reading == L"たたかう" || reading == L"たたかった") {
            if (endsWithAny({ L"病気と", L"自分と", L"睡魔と", L"寒さと", L"不安と" })) {
                outSurf = (reading == L"たたかう") ? L"闘う" : L"闘った";
                return true;
            }
            if (endsWithAny({ L"敵と", L"相手と", L"チームと", L"ボスと" })) {
                outSurf = (reading == L"たたかう") ? L"戦う" : L"戦った";
                return true;
            }
        } else if (reading == L"つぐ" || reading == L"ついだ") {
            if (endsWithAny({ L"お茶を", L"水を", L"ビールを", L"コーヒーを", L"お酒を" })) {
                outSurf = (reading == L"つぐ") ? L"注ぐ" : L"注いだ";
                return true;
            }
            if (endsWithAny({ L"会社を", L"家業を", L"跡を", L"店を", L"伝統を" })) {
                outSurf = (reading == L"つぐ") ? L"継ぐ" : L"継いだ";
                return true;
            }
        } else if (reading == L"つむ" || reading == L"つんだ") {
            if (endsWithAny({ L"花を", L"お茶を", L"いちごを", L"芽を" })) {
                outSurf = (reading == L"つむ") ? L"摘む" : L"摘んだ";
                return true;
            }
            if (endsWithAny({ L"経験を", L"実績を", L"荷物を", L"練習を", L"キャリアを" })) {
                outSurf = (reading == L"つむ") ? L"積む" : L"積んだ";
                return true;
            }
        } else if (reading == L"のぼる" || reading == L"のぼった") {
            if (endsWithAny({ L"太陽が", L"朝日が", L"煙が", L"気温が" })) {
                outSurf = (reading == L"のぼる") ? L"昇る" : L"昇った";
                return true;
            }
            if (endsWithAny({ L"階段を", L"坂を", L"川を", L"話題に" })) {
                outSurf = (reading == L"のぼる") ? L"上る" : L"上った";
                return true;
            }
            if (endsWithAny({ L"山に", L"木に", L"富士山に", L"岩に" })) {
                outSurf = (reading == L"のぼる") ? L"登る" : L"登った";
                return true;
            }
        } else if (reading == L"まく" || reading == L"まいた") {
            if (endsWithAny({ L"種を", L"種子を" })) {
                outSurf = (reading == L"まく") ? L"蒔く" : L"蒔いた";
                return true;
            }
            if (endsWithAny({ L"水を", L"豆を", L"塩を", L"餌を" })) {
                outSurf = (reading == L"まく") ? L"撒く" : L"撒いた";
                return true;
            }
            if (endsWithAny({ L"マフラーを", L"包帯を", L"タオルを", L"ネジを" })) {
                outSurf = (reading == L"まく") ? L"巻く" : L"巻いた";
                return true;
            }
        }
        return false;
    }

    static bool IsDynamicTimeKeyword(const std::wstring& reading) {
        return reading == L"きょう" || reading == L"あした" || reading == L"あす" ||
               reading == L"きのう" || reading == L"あさって" || reading == L"おととい" ||
               reading == L"いま" || reading == L"じかん" || reading == L"にちじ" ||
               reading == L"たいむすたんぷ" || reading == L"いそ" || reading == L"ゆにっくす" ||
               reading == L"ことし" || reading == L"らいねん" || reading == L"きょねん" ||
               reading == L"こんげつ" || reading == L"らいげつ" || reading == L"せんげつ" ||
               reading == L"こんげつまつ" || reading == L"らいげつまつ" || reading == L"ことしまつ" ||
               reading == L"こんしゅう" || reading == L"らいしゅう" || reading == L"せんしゅう";
    }

    static std::wstring FormatWithCommas(const std::wstring& digits) {
        std::wstring out;
        size_t n = digits.size();
        out.reserve(n + n / 3);
        for (size_t i = 0; i < n; ++i) {
            if (i > 0 && (n - i) % 3 == 0) out += L',';
            out += digits[i];
        }
        return out;
    }

    template<typename Fn>
    static void AddDynamicConversions(const std::wstring& reading, const std::wstring& rawAscii, Fn&& addCand) {
        auto addDateForOffset = [&](int dayOffset) {
            SYSTEMTIME stNow = {};
            GetLocalTime(&stNow);
            FILETIME ft = {};
            SystemTimeToFileTime(&stNow, &ft);
            ULARGE_INTEGER uli = {};
            uli.LowPart = ft.dwLowDateTime;
            uli.HighPart = ft.dwHighDateTime;
            int64_t delta = (int64_t)dayOffset * 86400LL * 10000000LL;
            uli.QuadPart = (ULONGLONG)((int64_t)uli.QuadPart + delta);
            ft.dwLowDateTime = uli.LowPart;
            ft.dwHighDateTime = uli.HighPart;
            SYSTEMTIME st = {};
            FileTimeToSystemTime(&ft, &st);

            static const wchar_t* kDow[7] = { L"日", L"月", L"火", L"水", L"木", L"金", L"土" };
            const wchar_t* dow = (st.wDayOfWeek < 7) ? kDow[st.wDayOfWeek] : L"";
            wchar_t buf[64] = {};
            wsprintfW(buf, L"%u年%u月%u日", st.wYear, st.wMonth, st.wDay);
            addCand(buf, L"日時", false, false, false, false);
            wsprintfW(buf, L"%04u/%02u/%02u", st.wYear, st.wMonth, st.wDay);
            addCand(buf, L"日時", false, false, false, false);
            wsprintfW(buf, L"%u月%u日(%s)", st.wMonth, st.wDay, dow);
            addCand(buf, L"日時", false, false, false, false);
            if (st.wYear >= 2019) {
                UINT reiwa = st.wYear - 2018;
                if (reiwa == 1) wsprintfW(buf, L"令和元年%u月%u日", st.wMonth, st.wDay);
                else wsprintfW(buf, L"令和%u年%u月%u日", reiwa, st.wMonth, st.wDay);
                addCand(buf, L"和暦", false, false, false, false);
            }
        };

        if (reading == L"きょう") { addDateForOffset(0); return; }
        if (reading == L"あした" || reading == L"あす") { addDateForOffset(1); return; }
        if (reading == L"きのう") { addDateForOffset(-1); return; }
        if (reading == L"あさって") { addDateForOffset(2); return; }
        if (reading == L"おととい") { addDateForOffset(-2); return; }

        if (reading == L"いま" || reading == L"じかん") {
            SYSTEMTIME st = {};
            GetLocalTime(&st);
            wchar_t buf[32] = {};
            wsprintfW(buf, L"%02u:%02u", st.wHour, st.wMinute);
            addCand(buf, L"時刻", false, false, false, false);
            wsprintfW(buf, L"%u時%u分", st.wHour, st.wMinute);
            addCand(buf, L"時刻", false, false, false, false);
            return;
        }

        if (reading == L"にちじ" || reading == L"たいむすたんぷ") {
            SYSTEMTIME st = {};
            GetLocalTime(&st);
            wchar_t buf[64] = {};
            if (reading == L"たいむすたんぷ") {
                wsprintfW(buf, L"%04u-%02u-%02u %02u:%02u", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute);
                addCand(buf, L"タイムスタンプ", false, false, false, false);
                wsprintfW(buf, L"%04u%02u%02u_%02u%02u", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute);
                addCand(buf, L"タイムスタンプ", false, false, false, false);
                wsprintfW(buf, L"%04u%02u%02u", st.wYear, st.wMonth, st.wDay);
                addCand(buf, L"タイムスタンプ", false, false, false, false);
            } else {
                wsprintfW(buf, L"%u年%u月%u日 %02u:%02u", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute);
                addCand(buf, L"日時", false, false, false, false);
                wsprintfW(buf, L"%04u/%02u/%02u %02u:%02u", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute);
                addCand(buf, L"日時", false, false, false, false);
            }
            return;
        }

        if (reading == L"ことし" || reading == L"らいねん" || reading == L"きょねん") {
            SYSTEMTIME st = {};
            GetLocalTime(&st);
            int y = (int)st.wYear + (reading == L"らいねん" ? 1 : (reading == L"きょねん" ? -1 : 0));
            wchar_t buf[32] = {};
            wsprintfW(buf, L"%d年", y);
            addCand(buf, L"西暦", false, false, false, false);
            if (y >= 2019) {
                wsprintfW(buf, L"令和%d年", y - 2018);
                addCand(buf, L"和暦", false, false, false, false);
            }
            return;
        }

        if (reading == L"こんげつ" || reading == L"らいげつ" || reading == L"せんげつ") {
            SYSTEMTIME st = {};
            GetLocalTime(&st);
            int y = (int)st.wYear;
            int m = (int)st.wMonth + (reading == L"らいげつ" ? 1 : (reading == L"せんげつ" ? -1 : 0));
            if (m > 12) { m = 1; ++y; }
            else if (m < 1) { m = 12; --y; }
            wchar_t buf[32] = {};
            wsprintfW(buf, L"%d年%d月", y, m);
            addCand(buf, L"日時", false, false, false, false);
            wsprintfW(buf, L"%d月", m);
            addCand(buf, L"日時", false, false, false, false);
            return;
        }

        if (reading == L"こんげつまつ" || reading == L"らいげつまつ" || reading == L"ことしまつ") {
            SYSTEMTIME st = {};
            GetLocalTime(&st);
            int y = (int)st.wYear;
            int m = (int)st.wMonth;
            if (reading == L"らいげつまつ") { if (++m > 12) { m = 1; ++y; } }
            else if (reading == L"ことしまつ") { m = 12; }
            auto daysInMonth = [](int yr, int mo) -> int {
                static const int kDays[12] = { 31,28,31,30,31,30,31,31,30,31,30,31 };
                int d = kDays[(mo - 1) % 12];
                if (mo == 2 && ((yr % 4 == 0 && yr % 100 != 0) || (yr % 400 == 0))) d = 29;
                return d;
            };
            int lastDay = daysInMonth(y, m);
            wchar_t buf[64] = {};
            wsprintfW(buf, L"%d年%d月%d日", y, m, lastDay);
            addCand(buf, L"日時", false, false, false, false);
            wsprintfW(buf, L"%04d/%02d/%02d", y, m, lastDay);
            addCand(buf, L"日時", false, false, false, false);
            return;
        }

        if (reading == L"いそ") {
            SYSTEMTIME st = {};
            GetLocalTime(&st);
            wchar_t buf[64] = {};
            wsprintfW(buf, L"%04u-%02u-%02uT%02u:%02u:%02u+09:00", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
            addCand(buf, L"ISO8601", false, false, false, false);
            wsprintfW(buf, L"%04u-%02u-%02u", st.wYear, st.wMonth, st.wDay);
            addCand(buf, L"ISO8601", false, false, false, false);
            return;
        }

        if (reading == L"ゆにっくす") {
            FILETIME ft = {};
            GetSystemTimeAsFileTime(&ft);
            ULARGE_INTEGER uli = {};
            uli.LowPart = ft.dwLowDateTime;
            uli.HighPart = ft.dwHighDateTime;
            unsigned long long unixSec = (uli.QuadPart - 116444736000000000ULL) / 10000000ULL;
            addCand(std::to_wstring(unixSec), L"Unix時刻", false, false, false, false);
            return;
        }

        if (reading == L"こんしゅう" || reading == L"らいしゅう" || reading == L"せんしゅう") {
            SYSTEMTIME stNow = {};
            GetLocalTime(&stNow);
            int deltaMon = (stNow.wDayOfWeek == 0) ? -6 : (1 - (int)stNow.wDayOfWeek);
            if (reading == L"らいしゅう") deltaMon += 7;
            else if (reading == L"せんしゅう") deltaMon -= 7;
            auto getDate = [&](int dayOff) -> SYSTEMTIME {
                FILETIME ft = {};
                SystemTimeToFileTime(&stNow, &ft);
                ULARGE_INTEGER uli = { ft.dwLowDateTime, ft.dwHighDateTime };
                uli.QuadPart = (ULONGLONG)((int64_t)uli.QuadPart + (int64_t)dayOff * 86400LL * 10000000LL);
                ft.dwLowDateTime = uli.LowPart; ft.dwHighDateTime = uli.HighPart;
                SYSTEMTIME st = {};
                FileTimeToSystemTime(&ft, &st);
                return st;
            };
            SYSTEMTIME mon = getDate(deltaMon);
            SYSTEMTIME sun = getDate(deltaMon + 6);
            wchar_t buf[64] = {};
            wsprintfW(buf, L"%u/%u(月)〜%u/%u(日)", mon.wMonth, mon.wDay, sun.wMonth, sun.wDay);
            addCand(buf, L"週間", false, false, false, false);
            return;
        }

        // Bidirectional Era Converter: 西暦 (e.g. "2026ねん") -> 和暦 ("令和8年") & 和暦 ("れいわ8ねん"/"へいせい12ねん"/"しょうわ60ねん") -> 西暦!
        if (reading.size() >= 6 && reading.size() <= 8 && reading.compare(reading.size() - 2, 2, L"ねん") == 0) {
            std::wstring yp = reading.substr(0, reading.size() - 2);
            bool allDig = !yp.empty();
            for (wchar_t c : yp) if (c < L'0' || c > L'9') { allDig = false; break; }
            if (allDig && yp.size() == 4) {
                int y = _wtoi(yp.c_str());
                wchar_t buf[32] = {};
                if (y >= 2019 && y <= 2100) {
                    if (y == 2019) wcscpy_s(buf, L"令和元年");
                    else wsprintfW(buf, L"令和%d年", y - 2018);
                    addCand(buf, L"和暦", false, false, false, false);
                } else if (y >= 1989 && y <= 2018) {
                    if (y == 1989) wcscpy_s(buf, L"平成元年");
                    else wsprintfW(buf, L"平成%d年", y - 1988);
                    addCand(buf, L"和暦", false, false, false, false);
                } else if (y >= 1926 && y <= 1988) {
                    if (y == 1926) wcscpy_s(buf, L"昭和元年");
                    else wsprintfW(buf, L"昭和%d年", y - 1925);
                    addCand(buf, L"和暦", false, false, false, false);
                }
            }
        }
        auto tryWarekiToSeireki = [&](const wchar_t* prefix, int baseYear, const wchar_t* kanjiEra) {
            size_t plen = wcslen(prefix);
            if (reading.size() <= plen + 2) return;
            if (reading.compare(0, plen, prefix) != 0) return;
            if (reading.compare(reading.size() - 2, 2, L"ねん") != 0) return;
            std::wstring np = reading.substr(plen, reading.size() - plen - 2);
            int eraYr = 0;
            if (np == L"がん" || np == L"1") eraYr = 1;
            else {
                bool allD = !np.empty();
                for (wchar_t c : np) if (c < L'0' || c > L'9') { allD = false; break; }
                if (!allD) return;
                eraYr = _wtoi(np.c_str());
            }
            if (eraYr >= 1 && eraYr <= 99) {
                wchar_t buf[32] = {};
                wsprintfW(buf, L"%s%d年", kanjiEra, eraYr);
                addCand(eraYr == 1 ? (std::wstring(kanjiEra) + L"元年") : std::wstring(buf), L"和暦", false, false, false, false);
                wsprintfW(buf, L"%d年", baseYear + eraYr);
                addCand(buf, L"西暦換算", false, false, false, false);
            }
        };
        tryWarekiToSeireki(L"れいわ", 2018, L"令和");
        tryWarekiToSeireki(L"へいせい", 1988, L"平成");
        tryWarekiToSeireki(L"しょうわ", 1925, L"昭和");

        // Dynamic comma-formatted numbers, Kanji numerals & currency (e.g. "10000" -> "10,000", "1万"; "3000えん" -> "3,000円", "3,300円(税込)")
        if (rawAscii.size() >= 2 && rawAscii.size() <= 12) {
            bool allDigits = true;
            for (wchar_t c : rawAscii) {
                if (c < L'0' || c > L'9') { allDigits = false; break; }
            }
            if (allDigits && rawAscii[0] != L'0') {
                if (rawAscii.size() >= 4) {
                    addCand(FormatWithCommas(rawAscii), L"桁区切り", false, false, false, false);
                }
                unsigned long long val = _wcstoui64(rawAscii.c_str(), nullptr, 10);
                if (val >= 10000ULL && val % 10000ULL == 0) {
                    addCand(std::to_wstring(val / 10000ULL) + L"万", L"数値", false, false, false, false);
                }
                if (val >= 10 && val <= 9999) {
                    static const wchar_t* kKanDig[10] = { L"", L"一", L"二", L"三", L"四", L"五", L"六", L"七", L"八", L"九" };
                    std::wstring ks;
                    unsigned long long t = val / 1000, h = (val / 100) % 10, te = (val / 10) % 10, o = val % 10;
                    if (t > 0) { if (t > 1) ks += kKanDig[t]; ks += L"千"; }
                    if (h > 0) { if (h > 1) ks += kKanDig[h]; ks += L"百"; }
                    if (te > 0) { if (te > 1) ks += kKanDig[te]; ks += L"十"; }
                    if (o > 0) ks += kKanDig[o];
                    if (!ks.empty()) addCand(ks, L"漢数字", false, false, false, false);
                }
            }
            // Japanese 7-digit Postal Code formatter & major city lookup (e.g. "1000001" -> "〒100-0001", "東京都千代田区千代田")
            if (allDigits && rawAscii.size() == 7) {
                std::wstring dashed = rawAscii.substr(0, 3) + L"-" + rawAscii.substr(3);
                addCand(L"〒" + dashed, L"郵便番号", false, false, false, false);
                addCand(dashed, L"郵便番号", false, false, false, false);
                struct ZipRow { std::wstring_view zip; const wchar_t* addr; };
                static constexpr ZipRow kZips[] = {
                    { L"1000001", L"東京都千代田区千代田" }, { L"1000005", L"東京都千代田区丸の内" },
                    { L"1010021", L"東京都千代田区外神田" }, { L"1040061", L"東京都中央区銀座" },
                    { L"1060032", L"東京都港区六本木" }, { L"1500001", L"東京都渋谷区神宮前" },
                    { L"1500002", L"東京都渋谷区渋谷" }, { L"1600022", L"東京都新宿区新宿" },
                    { L"1700013", L"東京都豊島区東池袋" }, { L"2200011", L"神奈川県横浜市西区高島" },
                    { L"0600001", L"北海道札幌市中央区北一条西" }, { L"9800021", L"宮城県仙台市青葉区中央" },
                    { L"4500002", L"愛知県名古屋市中村区名駅" }, { L"5300001", L"大阪府大阪市北区梅田" },
                    { L"5420076", L"大阪府大阪市中央区難波" }, { L"6008216", L"京都府京都市下京区東塩小路町" },
                    { L"6500001", L"兵庫県神戸市中央区加納町" }, { L"7300011", L"広島県広島市中区基町" },
                    { L"8120011", L"福岡県福岡市博多区博多駅前" }, { L"9000015", L"沖縄県那覇市久茂地" }
                };
                for (const auto& zr : kZips) {
                    if (zr.zip == rawAscii) {
                        addCand(zr.addr, L"住所", false, false, false, false);
                        break;
                    }
                }
            }
        }
        if (reading.size() >= 5 && reading.size() <= 14 && reading.compare(reading.size() - 2, 2, L"えん") == 0) {
            std::wstring numPart = reading.substr(0, reading.size() - 2);
            bool allDigits = !numPart.empty();
            for (wchar_t c : numPart) {
                if (c < L'0' || c > L'9') { allDigits = false; break; }
            }
            if (allDigits && numPart[0] != L'0') {
                if (numPart.size() >= 4) {
                    addCand(FormatWithCommas(numPart) + L"円", L"金額", false, false, false, false);
                }
                unsigned long long val = _wcstoui64(numPart.c_str(), nullptr, 10);
                if (val >= 100 && val <= 100000000ULL) {
                    unsigned long long taxIn = (val * 110ULL) / 100ULL;
                    addCand(FormatWithCommas(std::to_wstring(taxIn)) + L"円(税込)", L"税込10%", false, false, false, false);
                }
            }
        }
        // Dynamic units: 100ぱーせんと -> 100%, 36.5ど -> 36.5℃, 5きろ -> 5km/5kg, 100どる -> $100
        auto tryNumUnit = [&](const wchar_t* suffix, const wchar_t* unit1, const wchar_t* unit2, bool prefixSym = false) {
            size_t slen = wcslen(suffix);
            if (reading.size() <= slen || reading.compare(reading.size() - slen, slen, suffix) != 0) return;
            std::wstring numPart = reading.substr(0, reading.size() - slen);
            bool valid = !numPart.empty();
            for (wchar_t c : numPart) {
                if (!((c >= L'0' && c <= L'9') || c == L'.')) { valid = false; break; }
            }
            if (!valid) return;
            if (prefixSym) {
                addCand(std::wstring(unit1) + numPart, L"単位", false, false, false, false);
                if (unit2 && unit2[0]) addCand(numPart + unit2, L"単位", false, false, false, false);
            } else {
                addCand(numPart + unit1, L"単位", false, false, false, false);
                if (unit2 && unit2[0]) addCand(numPart + unit2, L"単位", false, false, false, false);
            }
        };
        tryNumUnit(L"ぱーせんと", L"%", L"％");
        tryNumUnit(L"ど", L"℃", L"度");
        tryNumUnit(L"きろ", L"km", L"kg");
        tryNumUnit(L"どる", L"$", L"ドル", true);
        tryNumUnit(L"まん", L"万", L"");
        tryNumUnit(L"おく", L"億", L"");
    }

    // Semantic Emoji, Kaomoji & Math/Tech Symbol Suggestions (80+ entries, added cleanly AFTER #1 Kanji/Kana word!)
    template<typename Fn>
    static void AddSemanticEmojiAndSymbols(const std::wstring& reading, Fn&& addCand) {
        struct EmojiRow { std::wstring_view key; const wchar_t* s1; const wchar_t* s2; };
        static constexpr EmojiRow kEmojis[] = {
            { L"みぎ", L"→", L"➡" }, { L"ひだり", L"←", L"⬅" },
            { L"うえ", L"↑", L"⬆" }, { L"した", L"↓", L"⬇" },
            { L"やじるし", L"→", L"←" }, { L"ちぇっく", L"✅", L"☑" },
            { L"まる", L"⭕", L"○" }, { L"ばつ", L"❌", L"×" },
            { L"けいこく", L"⚠️", L"⚠" }, { L"ひらめき", L"💡", L"✨" },
            { L"えがお", L"😊", L"( ˘ω˘ )" }, { L"わらい", L"😂", L"🤣" },
            { L"ぴえん", L"🥺", L"🥹" }, { L"はーと", L"❤️", L"💖" },
            { L"ほし", L"⭐", L"✨" }, { L"はくしゅ", L"👏", L"🙌" },
            { L"おいわい", L"🎉", L"🎊" }, { L"ほのお", L"🔥", L"" },
            { L"きらきら", L"✨", L"🌟" }, { L"おねがい", L"🙏", L"🙇" },
            { L"かんしゃ", L"🙏", L"💐" }, { L"おつかれ", L"☕", L"👏" },
            { L"おめ", L"🎉", L"🎂" }, { L"かんぱい", L"🍻", L"🥂" },
            // Kaomoji & expressive chat
            { L"かおもじ", L"(・∀・)", L"(´・ω・`)" }, { L"おじぎ", L"m(_ _)m", L"( ´∀｀)ゞ" },
            { L"ばんざい", L"\\(^o^)/", L"ヽ(=´▽`=)ﾉ" }, { L"しょぼん", L"(´・ω・`)", L"(´；ω；`)" },
            { L"きらーん", L"(✧ω✧)", L"(☆∀☆)" }, { L"てへ", L"(・ω<)", L"(ﾉ≧ڡ≦)" },
            { L"わーい", L"ヽ(´▽｀)/", L"(*ﾟ▽ﾟ*)" }, { L"なき", L"(´；ω；`)", L"😭" },
            { L"あせ", L"(;´д｀)", L"😅" }, { L"おどろき", L"(ﾟдﾟ)!", L"😲" },
            { L"ねむい", L"(˘ω˘)ｽﾔｧ", L"😴" }, { L"おっけー", L"👌", L"( ･ㅂ･)و ̑̑" },
            { L"りょうかい", L"🫡", L"(｀･ω･´)ゞ" }, { L"ありがとう", L"🙏", L"(*´∀人)" },
            { L"ごめん", L"🙇", L"m(_ _)m" }, { L"おめでとう", L"🎉", L"(*^▽^)/★*☆♪" },
            { L"がんばれ", L"💪", L"(و •̀ ᴗ •́ )و" }, { L"よろしく", L"🙇", L"(*´▽｀*)" },
            { L"おやすみ", L"🌙", L"(˘ω˘)" }, { L"おはよう", L"☀️", L"( ´ ▽ ` )ﾉ" },
            { L"ばいばい", L"👋", L"( ´Д｀)ﾉ~" }, { L"いかり", L"💢", L"(#ﾟДﾟ)" },
            // Everyday objects & status
            { L"めも", L"📝", L"🗒️" }, { L"めーる", L"📧", L"✉️" },
            { L"でんわ", L"📞", L"📱" }, { L"ぱそこん", L"💻", L"🖥️" },
            { L"かぎ", L"🔑", L"🔒" }, { L"ばぐ", L"🐛", L"🐞" },
            { L"ろけっと", L"🚀", L"" }, { L"かみなり", L"⚡", L"" },
            { L"おうかん", L"👑", L"🏆" }, { L"ぷれぜんと", L"🎁", L"" },
            { L"こーひー", L"☕", L"" }, { L"ごはん", L"🍚", L"🍽️" },
            { L"おんがく", L"🎵", L"🎶" }, { L"かめら", L"📷", L"📸" },
            { L"はれ", L"☀️", L"🌤️" }, { L"あめ", L"☔", L"🌧️" },
            { L"ゆき", L"❄️", L"☃️" }, { L"さくら", L"🌸", L"" },
            // Math & technical symbols
            { L"むげん", L"∞", L"" }, { L"おおよそ", L"≈", L"≒" },
            { L"ふとうごう", L"≠", L"≤" }, { L"ぷらすまいなす", L"±", L"" },
            { L"かける", L"×", L"✕" }, { L"わる", L"÷", L"" },
            { L"るーと", L"√", L"" }, { L"しぐま", L"Σ", L"σ" },
            { L"ぱい", L"π", L"" }, { L"でるた", L"Δ", L"δ" },
            { L"こぴーらいと", L"©", L"" }, { L"とれーどまーく", L"™", L"" },
            { L"れじすたーど", L"®", L"" }, { L"しぇくしょん", L"§", L"" },
            { L"まるいち", L"①", L"❶" }, { L"まるに", L"②", L"❷" },
            { L"まるさん", L"③", L"❸" }, { L"ぽいんと", L"・", L"●" }
        };
        for (const auto& row : kEmojis) {
            if (row.key == reading) {
                addCand(row.s1, L"記号・絵文字", false, false, false, false);
                if (row.s2 && row.s2[0]) addCand(row.s2, L"記号・絵文字", false, false, false, false);
                return;
            }
        }
    }

    // Katakana -> Official English brand / tech / AI / game name suggestions (120+ entries!)
    template<typename Fn>
    static void AddKatakanaEnglishSuggestions(const std::wstring& reading, Fn&& addCand) {
        struct KataEnRow { std::wstring_view key; const wchar_t* en; };
        static constexpr KataEnRow kKataEn[] = {
            // AI & LLM
            { L"ちゃっとじーぴーてぃー", L"ChatGPT" }, { L"じぇみに", L"Gemini" }, { L"くろーど", L"Claude" },
            { L"おーぷんえーあい", L"OpenAI" }, { L"あんそろぴっく", L"Anthropic" }, { L"でぃーぷしーく", L"DeepSeek" },
            { L"ぱーぷれきしてぃ", L"Perplexity" }, { L"はぎんぐふぇいす", L"Hugging Face" },
            { L"こぱいろっと", L"Copilot" }, { L"あんちぐらびてぃ", L"Antigravity" }, { L"かーそる", L"Cursor" },
            { L"みっどじゃーにー", L"Midjourney" }, { L"すてーぶるでぃふゅーじょん", L"Stable Diffusion" },
            // Languages & Frameworks
            { L"ぱいそん", L"Python" }, { L"たいぷすくりぷと", L"TypeScript" }, { L"じゃばすくりぷと", L"JavaScript" },
            { L"らすと", L"Rust" }, { L"ごーらんぐ", L"Go" }, { L"すうぃふと", L"Swift" }, { L"ことりん", L"Kotlin" },
            { L"じゃば", L"Java" }, { L"るびー", L"Ruby" }, { L"ぴーえいちぴー", L"PHP" }, { L"しーしゃーぷ", L"C#" },
            { L"しーぷらぷら", L"C++" }, { L"りあくと", L"React" }, { L"ねくすとじぇいえす", L"Next.js" },
            { L"びゅーじぇいえす", L"Vue.js" }, { L"すべるて", L"Svelte" }, { L"あんぎゅらー", L"Angular" },
            { L"ているうぃんど", L"Tailwind CSS" }, { L"ふらったー", L"Flutter" }, { L"のーどじぇいえす", L"Node.js" },
            { L"でぃーの", L"Deno" }, { L"ばん", L"Bun" }, { L"ばいと", L"Vite" }, { L"ぱいとーち", L"PyTorch" },
            { L"てんそるふろー", L"TensorFlow" }, { L"ららべる", L"Laravel" }, { L"じゃんご", L"Django" },
            { L"ふぁすとえーぴーあい", L"FastAPI" }, { L"えれくとろん", L"Electron" }, { L"たうり", L"Tauri" },
            // DevOps, Cloud & DB
            { L"ぎっとはぶ", L"GitHub" }, { L"ぎっとらぼ", L"GitLab" }, { L"どっかー", L"Docker" },
            { L"くーばねてぃす", L"Kubernetes" }, { L"てらふぉーむ", L"Terraform" }, { L"あんしぶる", L"Ansible" },
            { L"ぽすぐれ", L"PostgreSQL" }, { L"まいえすきゅーえる", L"MySQL" }, { L"えすきゅーらいと", L"SQLite" },
            { L"れでぃす", L"Redis" }, { L"もんごでぃーびー", L"MongoDB" }, { L"ぐらふきゅーえる", L"GraphQL" },
            { L"ばーせる", L"Vercel" }, { L"くらうどふれあ", L"Cloudflare" }, { L"すーぱべーす", L"Supabase" },
            { L"ふぁいあべーす", L"Firebase" }, { L"すとらいぷ", L"Stripe" }, { L"あずーる", L"Azure" },
            { L"えーだぶりゅーえす", L"AWS" }, { L"じーしーぴー", L"GCP" }, { L"ぶいえすこーど", L"VS Code" },
            { L"じぇっとぶれいんず", L"JetBrains" }, { L"りなっくす", L"Linux" }, { L"うぶんつ", L"Ubuntu" },
            // OS, Hardware & Big Tech
            { L"うぃんどうず", L"Windows" }, { L"まっくおーえす", L"macOS" }, { L"あんどろいど", L"Android" },
            { L"あいおーえす", L"iOS" }, { L"くろーむ", L"Chrome" }, { L"えっじ", L"Edge" },
            { L"さふぁり", L"Safari" }, { L"ふぁいあふぉっくす", L"Firefox" }, { L"ぶれいぶ", L"Brave" },
            { L"ぐーぐる", L"Google" }, { L"あっぷる", L"Apple" }, { L"まいくろそふと", L"Microsoft" },
            { L"あまぞん", L"Amazon" }, { L"めた", L"Meta" }, { L"えぬびでぃあ", L"NVIDIA" },
            { L"いんてる", L"Intel" }, { L"えーえむでぃー", L"AMD" }, { L"そにー", L"SONY" },
            { L"にんてんどう", L"Nintendo" }, { L"あいふぉん", L"iPhone" }, { L"あいぱっど", L"iPad" },
            { L"まっくぶっく", L"MacBook" }, { L"ぴくせる", L"Pixel" }, { L"ぎゃらくしー", L"Galaxy" },
            // Apps, Design, Creative & Social
            { L"ゆーちゅーぶ", L"YouTube" }, { L"でぃすこーど", L"Discord" }, { L"いんすたぐらむ", L"Instagram" },
            { L"てぃっくとっく", L"TikTok" }, { L"らいん", L"LINE" }, { L"すらっく", L"Slack" },
            { L"ずーむ", L"Zoom" }, { L"ちーむず", L"Teams" }, { L"のーしょん", L"Notion" },
            { L"おぶしでぃあん", L"Obsidian" }, { L"ふぃぐま", L"Figma" }, { L"きゃんば", L"Canva" },
            { L"ふぉとしょっぷ", L"Photoshop" }, { L"いらすとれーたー", L"Illustrator" },
            { L"ぷれみあぷろ", L"Premiere Pro" }, { L"あふたーえふぇくつ", L"After Effects" },
            { L"だびんちりぞるぶ", L"DaVinci Resolve" }, { L"ぶれんだー", L"Blender" },
            { L"ゆにてぃ", L"Unity" }, { L"あんりあるえんじん", L"Unreal Engine" },
            { L"おーびーえす", L"OBS Studio" }, { L"ついっち", L"Twitch" }, { L"すぽてぃふぁい", L"Spotify" },
            { L"ねっとふりっくす", L"Netflix" }, { L"すれっず", L"Threads" }, { L"ぶるーすかい", L"Bluesky" },
            { L"きーた", L"Qiita" }, { L"ぜん", L"Zenn" }, { L"ぴくしぶ", L"pixiv" }, { L"ぶーす", L"BOOTH" },
            // Games
            { L"まいくら", L"Minecraft" }, { L"ばろらんと", L"VALORANT" }, { L"えーぺっくす", L"Apex Legends" },
            { L"すぷらとぅーん", L"Splatoon" }, { L"ふぉーとないと", L"Fortnite" }, { L"すちーむ", L"Steam" },
            { L"ぷれいすてーしょん", L"PlayStation" }, { L"えっくすぼっくす", L"Xbox" }, { L"すいっち", L"Switch" }
        };
        for (const auto& row : kKataEn) {
            if (row.key == reading) {
                addCand(row.en, L"英字表記", false, true, false, false);
                return;
            }
        }
    }

    // Real-Time Predictive Completion (UserDict -> Learning -> Curated Everyday Phrases -> Net Dict)
    template<typename Fn>
    void AddPredictiveCandidates(const std::wstring& reading, bool enableLearning, Fn&& addCand, int maxPred = 4) {
        if (reading.size() < 2 || reading.size() > 10 || maxPred <= 0) return;
        for (wchar_t c : reading) {
            if (!((c >= 0x3041 && c <= 0x3096) || c == L'ー')) return;
        }
        int added = 0;

        // 1. User Dictionary prefix predictions (highest personal relevance!)
        if (!_userDict.empty() && added < maxPred) {
            for (const auto& kv : _userDict) {
                if (kv.first.size() > reading.size() &&
                    kv.first.compare(0, reading.size(), reading) == 0 && !kv.second.empty()) {
                    addCand(kv.second.back().text, L"予測・辞書", true, false, false, false);
                    if (++added >= maxPred) return;
                }
            }
        }

        // 2. Learning History prefix predictions
        if (enableLearning && !_learningDict.empty() && added < maxPred) {
            for (const auto& kv : _learningDict) {
                if (kv.first.size() > reading.size() &&
                    kv.first.compare(0, reading.size(), reading) == 0 && !kv.second.empty()) {
                    addCand(kv.second.back(), L"予測・学習", false, false, false, true);
                    if (++added >= maxPred) return;
                }
            }
        }

        // 3. Curated High-Frequency Everyday / Business / Chat / Dev Phrase Predictions (100+ phrases, zero-alloc!)
        struct PredEntry { std::wstring_view key; const wchar_t* text; };
        static constexpr PredEntry kPredTable[] = {
            { L"ありがとう", L"ありがとうございます" },
            { L"ありがとうございました", L"ありがとうございました" },
            { L"あしたよろ", L"明日よろしくお願いします" },
            { L"いじょう", L"以上、よろしくお願いいたします" },
            { L"いまから", L"今から向かいます" },
            { L"いってき", L"行ってきます" },
            { L"いってら", L"行ってらっしゃい" },
            { L"いつもお", L"いつもお世話になっております" },
            { L"おかえり", L"おかえりなさい" },
            { L"おくれて", L"遅れてすみません" },
            { L"おさきに", L"お先に失礼します" },
            { L"おせわに", L"お世話になっております" },
            { L"おつかれ", L"お疲れ様です" },
            { L"おつかれさまでした", L"お疲れ様でした" },
            { L"おてすう", L"お手数をおかけしますが" },
            { L"おねがい", L"お願いします" },
            { L"おねがいいたします", L"お願いいたします" },
            { L"おはよう", L"おはようございます" },
            { L"おまたせ", L"お待たせしました" },
            { L"おめでとう", L"おめでとうございます" },
            { L"おやすみ", L"おやすみなさい" },
            { L"おわりました", L"終わりました" },
            { L"かいぎお", L"会議お疲れ様でした" },
            { L"かいぜ", L"改善しました" },
            { L"かくにん", L"確認しました" },
            { L"かくにんい", L"確認いたしました" },
            { L"かくにんお", L"確認お願いします" },
            { L"かしこま", L"かしこまりました" },
            { L"かんりょう", L"完了しました" },
            { L"きょうも", L"今日もよろしくお願いします" },
            { L"きょうゆう", L"共有ありがとうございます" },
            { L"げんいん", L"原因を調査中です" },
            { L"ごかくに", L"ご確認よろしくお願いします" },
            { L"ごけんとう", L"ご検討よろしくお願いいたします" },
            { L"ごさしゅ", L"ご査収ください" },
            { L"ごしょうち", L"ご承知おきください" },
            { L"ごそうだ", L"ご相談があります" },
            { L"ごたいお", L"ご対応ありがとうございます" },
            { L"ごめいわ", L"ご迷惑をおかけしました" },
            { L"ごへんし", L"ご返信ありがとうございます" },
            { L"ごめんな", L"ごめんなさい" },
            { L"ごりょう", L"ご了承ください" },
            { L"ごれんら", L"ご連絡ありがとうございます" },
            { L"さいきど", L"再起動してください" },
            { L"さきほど", L"先ほどはお疲れ様でした" },
            { L"しつれい", L"失礼します" },
            { L"しつもん", L"質問があります" },
            { L"しゅうせ", L"修正しました" },
            { L"じゅんび", L"準備できました" },
            { L"しょうち", L"承知しました" },
            { L"しょうちい", L"承知いたしました" },
            { L"すみませ", L"すみません" },
            { L"たいおう", L"対応しました" },
            { L"たいおうあ", L"対応ありがとうございます" },
            { L"だいじょう", L"大丈夫です" },
            { L"たすかり", L"助かります" },
            { L"ただいま", L"ただいま戻りました" },
            { L"ちょうさ", L"調査します" },
            { L"ついかし", L"追加しました" },
            { L"てすとか", L"テスト完了しました" },
            { L"でぷろい", L"デプロイ完了しました" },
            { L"てんぷし", L"添付いたしました" },
            { L"なにかあ", L"何かあればご連絡ください" },
            { L"ねんのため", L"念のため確認します" },
            { L"はあくし", L"把握しました" },
            { L"ひきつづ", L"引き続きよろしくお願いします" },
            { L"びるどか", L"ビルド完了しました" },
            { L"ぷるりく", L"プルリクエスト作成しました" },
            { L"へんしん", L"返信遅れてすみません" },
            { L"ほんじつ", L"本日はありがとうございました" },
            { L"まーじし", L"マージしました" },
            { L"またれん", L"また連絡します" },
            { L"もうすぐ", L"もうすぐ着きます" },
            { L"もうしわ", L"申し訳ありません" },
            { L"もうしわけご", L"申し訳ございません" },
            { L"もんだい", L"問題ありません" },
            { L"よろしく", L"よろしくお願いします" },
            { L"よろしくお願いいたします", L"よろしくお願いいたします" },
            { L"りょうか", L"了解です" },
            { L"りょうかい", L"了解しました" },
            { L"れびゅー", L"レビューお願いします" },
            { L"わかりま", L"分かりました" }
        };
        // Note: scan small constexpr table (fits in cache lines, < 100 nanoseconds, zero sort fragility!)
        for (const auto& pe : kPredTable) {
            if (pe.key.size() >= reading.size() &&
                pe.key.compare(0, reading.size(), reading) == 0) {
                addCand(pe.text, L"予測", false, false, false, false);
                if (++added >= maxPred) return;
            }
        }

        // 4. Net / YouTuber / VTuber & Extra Practical Domain binary dict prefix prediction (reading.size() >= 3)
        if (_mappedExtra.IsOpen() && reading.size() >= 3 && added < maxPred) {
            std::vector<MappedCandEntry> exPrefs;
            if (GetDictionary().Extra().LookupPrefix(reading, exPrefs, (size_t)(maxPred - added))) {
                for (const auto& ep : exPrefs) {
                    addCand(ep.text, L"予測・実用", false, false, false, false);
                    if (++added >= maxPred) return;
                }
            }
        }
        if (_mappedNet.IsOpen() && reading.size() >= 3 && added < maxPred) {
            std::vector<MappedCandEntry> netPrefs;
            if (GetDictionary().Network().LookupPrefix(reading, netPrefs, (size_t)(maxPred - added))) {
                for (const auto& np : netPrefs) {
                    addCand(np.text, L"予測・ネット", false, false, false, false);
                    if (++added >= maxPred) return;
                }
            }
        }
    }

    static bool IsParticle1Char(wchar_t c) {
        switch (c) {
            case L'は': case L'が': case L'を': case L'に': case L'で':
            case L'と': case L'の': case L'も': case L'へ': case L'や':
            case L'か': case L'ね': case L'よ': case L'て': case L'な':
                return true;
            default:
                return false;
        }
    }

    static bool IsSymbolOnly(const std::wstring& s) {
        if (s.empty()) return false;
        for (wchar_t c : s) {
            if ((c >= 0x3041 && c <= 0x3096) || (c >= 0x30A1 && c <= 0x30FA) ||
                (c >= 0x4E00 && c <= 0x9FFF) || (c >= L'0' && c <= L'9') ||
                (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z')) {
                return false;
            }
        }
        return true;
    }

    static bool ContainsAnyDigit(const std::wstring& s) {
        for (wchar_t c : s) {
            if ((c >= L'0' && c <= L'9') || (c >= L'０' && c <= L'９')) return true;
        }
        return false;
    }

    static bool IsSyntheticMixedKanaJunk(const std::wstring& s) {
        // Detects auto-generated half-kanji + small-kana fragments like "会しゃ", "介しゃ", "解しゃ"
        if (s.size() < 3) return false;
        wchar_t last = s.back();
        if (last == L'ゃ' || last == L'ゅ' || last == L'ょ') {
            wchar_t prev = s[s.size() - 2];
            if (prev >= 0x3041 && prev <= 0x3096 && HasKanjiChar(s)) {
                return true;
            }
        }
        return false;
    }

    static int EverydayCandidateRankScore(const std::wstring& reading, const std::wstring& text, const std::wstring& ann, bool readingHasDigit) {
        int score = 0;
        if (IsSymbolOnly(text) || ann == L"絵文字" || ann == L"記号") {
            score += 95;
        } else {
            if (IsSyntheticMixedKanaJunk(text)) score += 75;
            if (!readingHasDigit && ContainsAnyDigit(text)) score += 65;
            if (ann == L"法律" || ann == L"沖縄" || ann == L"古語" || ann == L"旧字") score += 55;
            else if (ann == L"人名" || ann == L"地名" || ann == L"駅名") score += 45;
            else if (ann == L"連想") score += 30;
            else if (ann == L"複合") score += 15;
            else if (ann == L"活用" && reading.size() <= 2) score += 20; // Demote rare 2-char auto-inflected forms (e.g. 言ち/果ち) behind nouns!
            // Slightly prefer Kanji/common spelling over raw exact hiragana duplicate in system dict (unless natural hiragana word)
            if (text == reading && !IsNaturalHiraganaWord(reading)) score += 12;
        }
        return score;
    }

    bool ViterbiDecode(const std::wstring& reading, std::vector<ViterbiNode>& outPath,
                       bool afterPrecedingNoun = false, bool enableLearning = true,
                       const std::unordered_set<std::wstring>* penalizedSurfaces = nullptr) const {
        outPath.clear();
        size_t n = reading.size();
        if (n == 0 || n > 96) return false;

        static const std::unordered_set<std::wstring> kParticles1 = {
            L"は", L"が", L"を", L"に", L"で", L"と", L"の", L"も", L"へ", L"や", L"か", L"ね", L"よ"
        };
        static const std::unordered_set<std::wstring> kParticles2 = {
            L"から", L"まで", L"より", L"ので", L"のに", L"けど", L"には", L"では",
            L"とは", L"への", L"での", L"って", L"だけ", L"しか", L"など", L"かも",
            L"ても", L"でも", L"だよ", L"だね", L"かな", L"だし", L"じゃん",
            L"との", L"とか", L"んだ"
        };
        static const std::unordered_set<std::wstring> kAuxWords = {
            L"です", L"ます", L"した", L"して", L"ない", L"ある", L"いる", L"する",
            L"れる", L"たい", L"なる", L"くる", L"きた", L"きて", L"なく",
            L"すぎ", L"てる", L"てた", L"ちゃう", L"のか", L"んだ", L"やつ",
            L"ている", L"てある", L"ていた", L"ました", L"ません", L"でした", L"だった",
            L"だろう", L"できる", L"できた", L"なった", L"なって", L"られる", L"させる",
            L"される", L"された", L"されて", L"すぎる", L"すぎて", L"すぎた", L"ちゃった",
            L"なのか", L"ようか", L"そうか", L"こうか", L"てんだ", L"んだよ", L"んだね",
            L"やすい", L"にくい", L"だけど", L"ほしい",
            L"でしょう", L"ください", L"なくて", L"なくても", L"ように", L"ような",
            L"しました", L"します", L"なります", L"なりました", L"できます", L"できました",
            L"できません", L"しています", L"していました", L"してください", L"ませんでした",
            L"しやすい", L"しにくい", L"んだけど", L"だけどな", L"んだよね", L"ついてた",
            L"あったら", L"んだけどな", L"んだけどね", L"かもしれない",
            L"てしまう", L"てしまった", L"てしまいます", L"ていました",
            L"てみる", L"てみた", L"てみて", L"ておく", L"ておいた",
            L"てくる", L"てきた", L"ていく", L"ていった",
            L"てもらう", L"てもらった", L"てくれる", L"てくれた",
            L"てあげる", L"てあげた", L"ていただく", L"ていただいた",
            L"ていただけますか", L"させていただく", L"させていただきました",
            L"かもしれません", L"なければいけない", L"なければならない",
            L"でしょうか", L"ませんか", L"について", L"にとって",
            L"によって", L"に対して", L"において", L"ばかり", L"ながら",
            // pre.13 sim: inflection tails that the lattice used to emit as nouns/names (頼まレタ, 満足して以内,
            // 整理島庄, 掃除を設楽). "かった" is deliberately absent: it collides with 買った.
            L"れた", L"られた", L"いない", L"いなかった", L"なかった", L"しましょう", L"ましょう",
            L"したら", L"ましょうか",
            // 10k sim: 教えても|雷魔した -> 教えて|もらいました
            L"もらいました", L"もらいます", L"もらえますか", L"もらえる", L"もらえない", L"もらえた",
            L"に関して", L"として", L"としても", L"だけでなく", L"ばかりでなく",
            L"にもかかわらず", L"にあたって", L"にかけて", L"をめぐって",
            L"を通じて", L"を通して", L"をもとに", L"に基づき", L"に向けて",
            L"に応じて", L"に従って", L"に伴って", L"に比べて", L"に加えて",
            L"に限らず", L"をはじめ", L"てみませんか", L"ておきます",
            L"ておきました", L"ていただけます", L"ていただきたい",
            L"ておいて", L"ておくね", L"てほしい", L"てほしかった",
            L"てよかった", L"てみるね", L"てみたよ", L"じゃないかな",
            L"と思います", L"と思いました", L"いただけますでしょうか",
            L"たのに", L"てたのに", L"ないよ", L"ないね", L"ないな",
            L"てみよう", L"ていこう", L"てきたな", L"てきます", L"てきて",
            L"ていく", L"ていった", L"ておこう", L"ておきます", L"ておく",
            L"すぎない", L"すぎないで", L"すぎないでね", L"ちゃった",
            L"いただき", L"いただく", L"いただきました", L"おかけ", L"おかけして",
            L"なかった", L"れなかった", L"られなかった", L"けなかった", L"せなかった", L"てなかった", L"めなかった", L"べなかった",
            L"じゃない", L"じゃないか", L"じゃないかな", L"じゃないよ", L"じゃないね",
            L"んだろう", L"んだよね", L"くれない", L"くれないか", L"くれないかな", L"くれなかった",
            L"ていたら", L"いたら", L"だったら", L"ながら"
        };

        // DP state per position & POS node kind (8 states: 0=BOS, 1=User/Learn, 2=Noun, 3=Particle, 4=Aux, 5=Unknown, 6=VerbAdj, 7=Prefix)
        const int INF = 1000000000;
        struct DpCell {
            int cost = 1000000000;
            size_t prevPos = 0;
            int prevKind = 0;
            ViterbiNode node;
        };
        std::vector<std::array<DpCell, 8>> dp(n + 1);
        dp[0][afterPrecedingNoun ? 2 : 0].cost = 0;

        uint8_t relaxCtx = 0; // tag for the nodes relax() writes (ViterbiNode::ctx)
        // Zero-substr relax: only stores (start, end) indices; reading.substr() is materialized ONLY during backtracking!
        auto relax = [&](size_t i, size_t j, const std::wstring& surf, int kind, int wordCost) {
            if (penalizedSurfaces && (kind == 2 || kind == 6) && penalizedSurfaces->count(surf) > 0) {
                wordCost += 460; // Divert for N-best lattice alternative!
            }
            // v1.2.0-pre.13: pick the best predecessor state FIRST, then write the cell (and copy `surf`) at most ONCE
            // (previously the surface string could be re-assigned up to 8 times per relax call).
            int bestTotal = INF;
            int bestPk = -1;
            for (int pk = 0; pk < 8; ++pk) {
                int prevCost = dp[i][pk].cost;
                if (prevCost >= INF) continue;
                int total = prevCost + ViterbiTransitionCost(pk, kind) + wordCost;
                // 10k sim: a case particle を/が/は is never directly followed by another particle
                // (ミルクティーをの|みながら -> を|飲みながら, 152 DEV sentences with MS-IME off).
                if (kind == 3 && pk == 3) {
                    const std::wstring& ps = dp[i][3].node.surface;
                    if (ps == L"を" || ps == L"が" || ps == L"は") total += 700;
                }
                if (total < bestTotal) {
                    bestTotal = total;
                    bestPk = pk;
                }
            }
            auto& cell = dp[j][kind];
            if (bestPk >= 0 && bestTotal < cell.cost) {
                cell.cost = bestTotal;
                cell.prevPos = i;
                cell.prevKind = bestPk;
                cell.node.start = i;
                cell.node.end = j;
                cell.node.surface = surf;
                cell.node.kind = kind;
                cell.node.ctx = relaxCtx;
            }
        };

        // Reusable string buffers to eliminate O(N*20) heap allocations in inner loop!
        std::wstring sub;
        sub.reserve(24);
        std::wstring topSurf;
        topSurf.reserve(24);
        std::wstring lmKeyBuf;
        lmKeyBuf.reserve(48);
        const bool hasUserDict = !_userDict.empty();
        const bool hasLearnDict = enableLearning && !_learningDict.empty() && !Learn1210(1);
        const bool hasLm = _mappedLm.IsOpen();
        // Lengths up to this floor are never pruned: hash-table sources (aux words, particles, subsidiary verbs,
        // frequent-top overrides, contextual rules, user/learning/bigram dictionaries) have no prefix index.
        const size_t kPruneFloor = std::max<size_t>({ (size_t)10, FrequentTopMaxKeyLen(), _maxDynKeyLen });

        for (size_t i = 0; i < n; ++i) {
            bool anyReachable = false;
            for (int pk = 0; pk < 8; ++pk) {
                if (dp[i][pk].cost < INF) { anyReachable = true; break; }
            }
            if (!anyReachable) continue;

            // Atomic non-hiragana run fast path!
            // Never split already-converted Kanji (運転), Katakana (ドライブ), ASCII, or typed symbols (( ) ? !) into 1-char junk!
            wchar_t ch0 = reading[i];
            auto isHiraChar = [](wchar_t c) { return (c >= 0x3041 && c <= 0x3096) || c == 0x30FC; };
            auto isKataChar = [](wchar_t c) { return (c >= 0x30A1 && c <= 0x30FA) || c == 0x30FC; };
            auto isKanjiChar = [](wchar_t c) { return (c >= 0x4E00 && c <= 0x9FFF); };
            if (!isHiraChar(ch0)) {
                size_t j = i + 1;
                if (isKataChar(ch0)) {
                    while (j < n && isKataChar(reading[j])) ++j;
                } else if (isKanjiChar(ch0)) {
                    while (j < n && isKanjiChar(reading[j])) ++j;
                } else if ((ch0 >= L'0' && ch0 <= L'9') || (ch0 >= L'A' && ch0 <= L'Z') || (ch0 >= L'a' && ch0 <= L'z')) {
                    while (j < n && ((reading[j] >= L'0' && reading[j] <= L'9') ||
                                     (reading[j] >= L'A' && reading[j] <= L'Z') ||
                                     (reading[j] >= L'a' && reading[j] <= L'z') ||
                                     reading[j] == L'.' || reading[j] == L'_' || reading[j] == L'-')) ++j;
                }
                sub.assign(reading.data() + i, j - i);
                relax(i, j, sub, 2, 120);
                continue;
            }

            // Compute best preceding context string at position i for intra-sentence homophone & bigram disambiguation!
            // If previous node is a 1-char particle (を/に/が/で), combine [prevContent + particle] (e.g. "音楽" + "を" -> "音楽を")!
            std::wstring leftCtx;
            if (i > 0) {
                int bestPk = -1;
                int bestPrevCost = INF;
                for (int pk = 1; pk < 8; ++pk) {
                    if (dp[i][pk].cost < bestPrevCost) {
                        bestPrevCost = dp[i][pk].cost;
                        bestPk = pk;
                    }
                }
                if (bestPk >= 1) {
                    const auto& prevCell = dp[i][bestPk];
                    if (bestPk == 3 && prevCell.node.surface.size() == 1 && prevCell.prevPos < i) {
                        const auto& pprev = dp[prevCell.prevPos][prevCell.prevKind];
                        if (!pprev.node.surface.empty()) {
                            leftCtx = pprev.node.surface + prevCell.node.surface;
                        }
                    } else {
                        leftCtx = prevCell.node.surface;
                    }
                }
            }

            size_t maxLen = std::min((size_t)20, n - i);
            // v1.2.0-pre.13: Mozc-style common-prefix pruning. Each mmap / constexpr source reports whether ANY key
            // still starts with reading[i, i+len). Once a source is dead it is never probed again at this position,
            // and when every source is dead (and no hash-map user/learn dict can match) the length loop stops.
            bool jpAlive = true, netAlive = true, extraAlive = true, lmAlive = hasLm, trendAlive = true;
            const bool jpMapped = _mappedJp.IsOpen();
            for (size_t len = 1; len <= maxLen; ++len) {
                sub.assign(reading.data() + i, len);
                if (len > kPruneFloor &&
                    jpMapped && !jpAlive && !netAlive && !extraAlive && !lmAlive && !trendAlive &&
                    !FrequentPhraseHasPrefix(std::wstring_view(sub))) {
                    break;
                }
                // Trending entry for this substring: resolved at most ONCE per (i, len) and shared by 2.5 / 2.6 / 2.7.
                const AddyTrending::TrendingEntry* subTrend = nullptr;
                if (len >= 2 && trendAlive) {
                    subTrend = AddyTrending::FindEx(std::wstring_view(reading.data() + i, len), trendAlive);
                }

                // 1. User Dictionary (highest priority, lowest cost!)
                if (hasUserDict) {
                    auto uit = _userDict.find(sub);
                    if (uit != _userDict.end() && !uit->second.empty()) {
                        relax(i, i + len, uit->second.back().text, 1, 80 - (int)len * 55);
                    }
                }

                // 2. Learning History (and Intra-Sentence Bigram Learning!)
                if (hasLearnDict) {
                    auto lit = _learningDict.find(sub);
                    if (lit != _learningDict.end() && !lit->second.empty()) {
                        relax(i, i + len, lit->second.back(), 1, 160 - (int)len * 50);
                    }
                    if (!leftCtx.empty() && !_bigramLearn.empty()) {
                        auto bit = _bigramLearn.find(leftCtx);
                        if (bit != _bigramLearn.end()) {
                            auto brit = bit->second.find(sub);
                            if (brit != bit->second.end() && !brit->second.empty()) {
                                relax(i, i + len, brit->second, 1, 90 - (int)len * 80);
                            }
                        }
                    }
                }

                // 2.25. Japanese Subsidiary Verbs (補助動詞) after 'て'/'で' ALWAYS stay Hiragana! (Mozc/ATOK grammar rule!)
                // e.g. やって+みよう->やってみよう, 伝えて+おきます->伝えておきます, 買って+いく->買っていく, 持って+いこう->持っていこう
                bool fastMatched = false;
                // (10k sim: で is the te-form only after ん/い — 読んで/泳いで. 飛行機で|いきます is the particle で + 行きます.)
                const bool teLeft = !leftCtx.empty() && (leftCtx.back() == L'て' ||
                    (leftCtx.back() == L'で' && leftCtx.size() >= 2 &&
                     (leftCtx[leftCtx.size() - 2] == L'ん' || leftCtx[leftCtx.size() - 2] == L'い')));
                if (teLeft && len >= 2 && len <= 6) {
                    static const std::unordered_set<std::wstring> kSubsidiaryVerbs = {
                        L"みる", L"みた", L"みて", L"みよう", L"みます", L"みました",
                        L"おく", L"おいた", L"おいて", L"おこう", L"おきます", L"おきました",
                        L"いく", L"いった", L"いって", L"いこう", L"いきます", L"いきました",
                        L"くる", L"きた", L"きて", L"きます", L"きました",
                        L"しまう", L"しまった", L"しまって", L"しまいます", L"しまいました",
                        L"あげる", L"あげた", L"あげて", L"くれる", L"くれた", L"くれて",
                        L"もらう", L"もらった", L"もらって", L"ほしい", L"ほしかった",
                        L"いただく", L"いただいた", L"いただきます", L"いただきました"
                    };
                    if (kSubsidiaryVerbs.count(sub) > 0) {
                        relax(i, i + len, sub, 4, 90 - (int)len * 115);
                        fastMatched = true;
                    }
                }

                // 2.3. Intra-Sentence Contextual Homophone Disambiguation & Pre-Trained Statistical Bigram LM (addy_lm.bin)
                if (!fastMatched && !leftCtx.empty() && len >= 2 && len <= 8) {
                    topSurf.clear();
                    if (len <= 5 && LookupContextualHomophone(leftCtx, sub, topSurf)) {
                        relaxCtx = 1;
                        relax(i, i + len, topSurf, 6, 110 - (int)len * 115);
                        relaxCtx = 0;
                        fastMatched = true;
                    } else if (hasLm) {
                        int biBonus = 0;
                        if (_mappedLm.LookupBigram(leftCtx, sub, topSurf, biBonus, lmKeyBuf)) {
                            relaxCtx = 2;
                            relax(i, i + len, topSurf, 6, 620 + biBonus - (int)len * 115);
                            relaxCtx = 0;
                            fastMatched = true;
                        }
                    }
                }

                // 2.35. Pre-Trained Statistical Unigram LM Prior (Mozc-style wcost + POS class from addy_lm.bin)
                // Core everyday words (uniBias <= -200) lock in natural Japanese and block obscure ateji / forced Katakana!
                if (len > 12) lmAlive = false; // unigram prior is only consulted up to 12 chars
                if (!fastMatched && lmAlive && len >= 2 && len <= 12) {
                    int uniBias = 0, uniPos = 2;
                    topSurf.clear();
                    if (_mappedLm.LookupUnigramEx(sub, topSurf, uniBias, uniPos, lmAlive)) {
                        int posKind = (uniPos == 6 || uniPos == 7) ? uniPos : 2;
                        relaxCtx = 4;
                        relax(i, i + len, topSurf, posKind, 700 + uniBias - (int)len * 115);
                        relaxCtx = 0;
                        if (uniBias <= -200) {
                            fastMatched = true;
                        }
                    }
                }

                // 2.4. Context-aware frequent Japanese collocations (e.g. かみをきる->髪を切る, しゃしんをとる->写真を撮る)
                if (!fastMatched && len >= 4 && len <= 18) {
                    topSurf.clear();
                    if (LookupFrequentPhrase(sub, topSurf)) {
                        relaxCtx = 1; // a curated whole-phrase collocation: the words decide each other
                        relax(i, i + len, topSurf, 2, 120 - (int)len * 115);
                        relaxCtx = 0;
                        fastMatched = true;
                    }
                }

                // 2.5. Curated Trending / Buzzword / Net Slang Dictionary (ZERO-ALLOC constexpr binary search!)
                // Only unambiguous non-emoji entries override Viterbi so general words (e.g. 誕生日, 空, 米) stay 100% intact!
                if (!fastMatched && subTrend && !subTrend->ambiguous) {
                    topSurf.assign(subTrend->primary);
                    if (!IsSymbolOnly(topSurf)) {
                        relaxCtx = 8; // Addy's curated buzzword dictionary (Claude, アルハラ, ギガくる)
                        relax(i, i + len, topSurf, 2, 380 - (int)len * 115);
                        relaxCtx = 0;
                        fastMatched = true;
                    }
                }

                // 2.6. Zero-Copy Memory-Mapped YouTuber / VTuber / Net Slang Dictionary (addy_net.bin)
                // Guard: len >= 3, NEVER emit emoji-only, NEVER hijack substrings starting with a particle,
                // NEVER override natural hiragana or force unverified pure-Katakana!
                if (!fastMatched && len >= 3 && netAlive && _mappedNet.IsOpen() && !IsNaturalHiraganaWord(sub)) {
                    wchar_t fc = sub[0];
                    bool startsParticle = (fc == L'は' || fc == L'が' || fc == L'を' || fc == L'に' || fc == L'で' || fc == L'の' || fc == L'と');
                    if (!startsParticle || len >= 5) {
                        std::wstring_view sv(reading.data() + i, len);
                        const auto* te = subTrend;
                        if (te == nullptr || !te->ambiguous) {
                            topSurf.clear();
                            if (!LookupFrequentTopOverride(sub, topSurf)) {
                                topSurf.clear();
                                if (_mappedNet.LookupTopEx(sv, topSurf, netAlive) && !topSurf.empty() && !IsSymbolOnly(topSurf) && !AddyTrending::EverydayNet1210(sv)) {
                                    bool badKata = IsPureKatakanaWord(topSurf) && !HasLoanwordMarker(topSurf) && len <= 4;
                                    if (!badKata) {
                                        relaxCtx = 16; // net / YouTuber dictionary (ぼっち・ざ・ろっく！)
                                        relax(i, i + len, topSurf, 2, 560 - (int)len * 115);
                                        relaxCtx = 0;
                                        fastMatched = true;
                                    }
                                }
                            }
                        }
                    }
                }

                // 2.7. Zero-Copy Memory-Mapped Practical / IT / Business / Geo / Idiom Dictionary (addy_extra.bin)
                if (!fastMatched && len >= 3 && extraAlive && _mappedExtra.IsOpen() && !IsNaturalHiraganaWord(sub)) {
                    wchar_t fc = sub[0];
                    bool startsParticle = (fc == L'は' || fc == L'が' || fc == L'を' || fc == L'に' || fc == L'で' || fc == L'の' || fc == L'と');
                    if (!startsParticle || len >= 5) {
                        std::wstring_view sv(reading.data() + i, len);
                        const auto* te = subTrend;
                        if (te == nullptr || !te->ambiguous) {
                            topSurf.clear();
                            if (!LookupFrequentTopOverride(sub, topSurf)) {
                                topSurf.clear();
                                if (_mappedExtra.LookupTopEx(sv, topSurf, extraAlive) && !topSurf.empty() && !IsSymbolOnly(topSurf)) {
                                    bool badKata = IsPureKatakanaWord(topSurf) && !HasLoanwordMarker(topSurf) && len <= 4;
                                    if (!badKata) {
                                        relax(i, i + len, topSurf, 2, 570 - (int)len * 115);
                                        fastMatched = true;
                                    }
                                }
                            }
                        }
                    }
                }

                // 3. Particles (1-char O(1) switch & 2-char) + Guarded 1-char Kanji Nouns before case particles!
                if (len == 1) {
                    if (IsParticle1Char(reading[i])) {
                        relax(i, i + 1, sub, 3, 260);
                    }
                    // Guarded 1-char Japanese Kanji nouns (e.g. てがいたい->手が痛い, めがつかれた->目が疲れた, ひをつける->火をつける, えがうまい->絵が上手い)
                    if (i + 1 < n && (i == 0 || dp[i][3].cost < INF)) {
                        wchar_t nxt = reading[i + 1];
                        bool nxtCase = (nxt == L'を' || nxt == L'が' || nxt == L'に' || nxt == L'で' || nxt == L'の' || nxt == L'は' || nxt == L'も');
                        if (nxtCase) {
                            const wchar_t* k1 = nullptr;
                            switch (reading[i]) {
                                case L'て': k1 = L"手"; break;
                                case L'め': k1 = L"目"; break;
                                case L'え': if (nxt == L'を' || nxt == L'が' || nxt == L'の' || nxt == L'に' || nxt == L'で') k1 = L"絵"; break;
                                case L'ひ': if (nxt == L'を' || nxt == L'が' || nxt == L'に') k1 = L"火"; break;
                                case L'ち': if (nxt == L'が' || nxt == L'を' || nxt == L'の') k1 = L"血"; break;
                                case L'き': if (nxt == L'を' || nxt == L'が' || nxt == L'に' || nxt == L'の') k1 = L"木"; break;
                                case L'は': if (nxt == L'を' || nxt == L'が') k1 = L"歯"; break;
                                case L'い': if (nxt == L'が' || nxt == L'に' || nxt == L'の') k1 = L"胃"; break;
                                case L'け': if (nxt == L'が' || nxt == L'を' || nxt == L'の') k1 = L"毛"; break;
                                case L'ね': if (nxt == L'が' || nxt == L'を' || nxt == L'の') k1 = L"根"; break;
                                case L'ゆ': if (nxt == L'が' || nxt == L'を' || nxt == L'に') k1 = L"湯"; break;
                                case L'わ': if (nxt == L'を' || nxt == L'が' || nxt == L'の') k1 = L"輪"; break;
                                case L'な': if (nxt == L'を' || nxt == L'が') k1 = L"名"; break;
                                default: break;
                            }
                            if (k1) {
                                relax(i, i + 1, k1, 2, 460);
                            }
                        }
                    }
                    continue;
                }
                if (len == 2 && kParticles2.count(sub)) {
                    relax(i, i + 2, sub, 3, 230);
                }

                // 4. Auxiliaries / Conjugation Endings (expanded up to len <= 10!)
                if (len >= 2 && len <= 10 && kAuxWords.count(sub)) {
                    int auxCost = (len == 2) ? 240 : (210 - (int)len * 55);
                    relax(i, i + len, sub, 4, auxCost);
                }

                // 4.5. Natural Hiragana pronouns/adverbs (これ/それ/とても/ように etc.)
                if (len >= 2 && len <= 6 && IsNaturalHiraganaWord(sub)) {
                    relax(i, i + len, sub, 2, 620 - (int)len * 95);
                }

                // 5. System / Binary Dictionary Content Word (zero-vector-allocation LookupTop fast path!)
                if (!fastMatched && len >= 2) {
                    topSurf.clear();
                    bool verifiedKata = false;
                    if (!LookupFrequentTopOverride(sub, topSurf)) {
                        std::wstring_view subView(reading.data() + i, len);
                        if (jpMapped) {
                            if (jpAlive) _mappedJp.LookupTopEx(subView, topSurf, jpAlive, &verifiedKata);
                        } else {
                            auto sit = _systemDict.find(sub);
                            if (sit != _systemDict.end() && !sit->second.empty()) {
                                topSurf = sit->second[0].text;
                            }
                        }
                    }
                    if (!topSurf.empty()) {
                        // Mozc-style cost calibration: unverified dictionary entries start higher than core LM words
                        // and NEVER get a blind Kanji ateji bonus or hijack everyday Hiragana as forced Katakana!
                        int wordCost = 1040 - (int)len * 105;
                        bool isPureKata = IsPureKatakanaWord(topSurf);
                        if (IsSymbolOnly(topSurf)) {
                            wordCost += 600; // Never prefer math/emoji symbols (e.g. かける->×) inside sentences!
                        } else if (!ContainsAnyDigit(sub) && ContainsAnyDigit(topSurf)) {
                            wordCost += 650; // Never inject mysterious numbers (5日, 7日, 8日, 6, 7) into pure-kana sentences!
                        } else if (isPureKata) {
                            // Strongly penalize unverified pure-Katakana (e.g. チャント, ソロソロ, アレバ, ダカラ, タハア)
                            if (verifiedKata && !IsNaturalHiraganaWord(sub)) {
                                wordCost += 80; // pre.13 sim: dictionary-first loanword (タイヤ, サイズ, ボタン, マイク)
                            } else if (!HasLoanwordMarker(topSurf)) {
                                wordCost += (len <= 3) ? 520 : 280;
                            } else {
                                wordCost += 80;
                            }
                        } else if (topSurf != sub) {
                            wordCost -= 10;
                        }

                        // Avoid rare single-word collisions on [stem + particle] (e.g. きょうは->教派, ねこと->猫戸, へいく->平工)
                        // Guard: if next char is itself a case particle (e.g. しごと+を), sub is a noun (仕事), NOT stem+particle!
                        bool nextIsCaseParticle = (i + len < n) &&
                            (reading[i + len] == L'は' || reading[i + len] == L'が' || reading[i + len] == L'を' ||
                             reading[i + len] == L'に' || reading[i + len] == L'で' || reading[i + len] == L'へ');
                        if (!nextIsCaseParticle && len >= 3 &&
                            (sub.back() == L'は' || sub.back() == L'が' || sub.back() == L'を' ||
                             sub.back() == L'に' || sub.back() == L'で' || sub.back() == L'へ' ||
                             sub.back() == L'と' || sub.back() == L'の' || sub.back() == L'も') &&
                            (topSurf.back() != sub.back() || topSurf == sub)) {
                            std::wstring_view stemView(reading.data() + i, len - 1);
                            // pre.13 sim: a loanword whose last mora merely looks like a particle (コスト, ペット,
                            // プレゼント, アンケート) is not [stem + と/の]; keep the guard when the stem is itself a
                            // verb / function word (あると, いると, あるの).
                            bool loanwordWhole = false;
                            if (isPureKata && sub.back() == L'と' && topSurf.back() == L'ト' &&
                                (verifiedKata || HasLoanwordMarker(topSurf))) {
                                std::wstring stemStr(stemView);
                                std::wstring lmS; int lmB = 0, lmP = 2;
                                bool stemIsVerb = hasLm && _mappedLm.LookupUnigram(stemStr, lmS, lmB, lmP) && lmP == 6;
                                loanwordWhole = !stemIsVerb && !IsNaturalHiraganaWord(stemStr) && kAuxWords.count(stemStr) == 0;
                            }
                            if (loanwordWhole) {
                                // no penalty
                            } else if ((_mappedJp.IsOpen() && _mappedJp.Contains(stemView)) ||
                                HasSystemWord(std::wstring(stemView)) ||
                                (hasUserDict && _userDict.find(std::wstring(stemView)) != _userDict.end())) {
                                wordCost += 520;
                            }
                        }
                        if (len >= 3 && (sub.front() == L'へ' || sub.front() == L'を' || sub.front() == L'は' || sub.front() == L'が') &&
                            topSurf.front() != sub.front()) {
                            std::wstring_view tailView(reading.data() + i + 1, len - 1);
                            if (_mappedJp.IsOpen() && _mappedJp.Contains(tailView)) {
                                wordCost += 320;
                            }
                        }

                        relax(i, i + len, topSurf, 2, wordCost);
                    }
                }
            }

            // 6. Unknown 1-char hiragana fallback (ensures lattice is always connected)
            sub.assign(reading.data() + i, 1);
            relax(i, i + 1, sub, 5, 1260);
        }

        // Backtrack minimum-cost path at position n (8 POS states)
        int bestKind = -1;
        int bestCost = INF;
        for (int k = 1; k < 8; ++k) {
            if (dp[n][k].cost < bestCost) {
                bestCost = dp[n][k].cost;
                bestKind = k;
            }
        }
        if (bestKind < 0) return false;

        size_t pos = n;
        int k = bestKind;
        while (pos > 0) {
            const auto& cell = dp[pos][k];
            ViterbiNode nd = cell.node;
            nd.reading = reading.substr(nd.start, nd.end - nd.start);
            outPath.push_back(std::move(nd));
            pos = cell.prevPos;
            k = cell.prevKind;
        }
        std::reverse(outPath.begin(), outPath.end());
        return !outPath.empty();
    }

    // Convert a Japanese Hiragana span using UserDict + Viterbi DP Lattice + MS-IME
    std::wstring ConvertJpSpanSmart(const std::wstring& jpKana, bool useMsImeFallback, bool afterPrecedingNoun = false) {
        if (jpKana.empty()) return jpKana;
        static const wchar_t kMixedParticles[] = L"はがをにでとのもへや";
        if (jpKana.size() == 1 && wcschr(kMixedParticles, jpKana[0]) != nullptr) {
            return jpKana;
        }
        // Check exact user dict / learning first
        auto uit = _userDict.find(jpKana);
        if (uit != _userDict.end() && !uit->second.empty()) return uit->second.back().text;

        auto lit = _learningDict.find(jpKana);
        if (lit != _learningDict.end() && !lit->second.empty() && !Learn1210(1)) return lit->second.back();

        // Avoid rare single-word noun collisions on [stem + particle] (e.g. きょうは -> 教派 instead of 今日は!)
        bool endsWithTopicParticle = (jpKana.size() >= 3 && jpKana.back() == L'は' &&
            HasSystemWord(jpKana.substr(0, jpKana.size() - 1)));

        if (!endsWithTopicParticle && !(afterPrecedingNoun && jpKana.size() >= 2 && wcschr(kMixedParticles, jpKana[0]) != nullptr)) {
            std::vector<MappedCandEntry> mc;
            if (_mappedJp.IsOpen() && GetDictionary().Japanese().Lookup(jpKana, mc, 1) && !mc.empty()) {
                return mc[0].text;
            }
            auto sit = _systemDict.find(jpKana);
            if (sit != _systemDict.end() && !sit->second.empty()) {
                return sit->second[0].text;
            }
        }

        // Multi-word Japanese span: if any user word appears inside, prefer Viterbi DP!
        std::vector<ViterbiNode> path;
        if (ViterbiDecode(jpKana, path, afterPrecedingNoun)) {
            bool hasUserOrLearn = false;
            std::wstring vitText;
            for (const auto& nd : path) {
                if (nd.kind == 1) hasUserOrLearn = true;
                vitText += nd.surface;
            }
            if (hasUserOrLearn || !useMsImeFallback) {
                return vitText;
            }
            // Otherwise try MS-IME and fall back to Viterbi DP
            std::wstring msTop;
            QueryMsIme(jpKana, [&](const std::wstring& t, const std::wstring&) {
                if (msTop.empty() && !t.empty()) msTop = t;
            });
            if (!msTop.empty()) return msTop;
            return vitText;
        }

        if (useMsImeFallback && jpKana.size() >= 2) {
            std::wstring msTop;
            QueryMsIme(jpKana, [&](const std::wstring& t, const std::wstring&) {
                if (msTop.empty() && !t.empty()) msTop = t;
            });
            if (!msTop.empty()) return msTop;
        }
        return jpKana;
    }

    // Meltype x ATOK Joint JP+EN Mixed Sentence Lattice Converter!
    // Handles arbitrary multi-segment mixed input like:
    //   "kyouhagoogledekensaku" -> "今日はGoogleで検索" / "今日はgoogleで検索"
    //   "PythondeAPIwotukuru"   -> "PythonでAPIを作る"
    //   "GitHubniPushsuru"      -> "GitHubにPushする"
    //   "watashinoiPhone"       -> "私のiPhone"
    //   "v1.0.1desu"            -> "v1.0.1です"
    //
    // v1.2.10 (ADDY_TUNE mix1210, bits; 0 = as v1.2.9): 1 = a capital letter tells where an English word begins, and the word ends
    // where the rest reads best as Japanese (SplitMixed1210): Busha|yasui -> Bus|hayasui; marks and digits may stand in the sentence.
    // 2 = the sentence goes through the ordinary conversion with the English words in it (ConvertMixed1210); until v1.2.9 every
    // piece between two English words was converted alone by the old lattice (Dataの|引き継ぎに失敗して -> 日き継ぎに).
    // 4 = when no capital begins an English word, the Shift key was a slip: Japanese (Kyouhasamui: until v1.2.9 "Kyouhasamui").
    bool Mixed1210(int bit) const { return _mappedStat.IsOpen() && (Tune(L"mix1210", 0x7fffffff) & bit) != 0; }
    using MixedPart = std::pair<bool, std::wstring>; // English word (as typed) / Kana

    // Romaji with marks and digits -> Kana; false when letters are left over.
    bool MixedKana1210(std::wstring_view raw, std::wstring& kana) const {
        std::wstring buf;
        kana.clear();
        for (const wchar_t c : raw) _romajiHelper.Feed(c, buf, kana);
        _romajiHelper.FlushPendingN(buf, kana);
        for (const wchar_t c : kana) if (StatLattice::IsAsciiAlpha(c)) return false;
        return true;
    }
    // How well `kana` reads after an English word, in the word model's cost units (up to the first comma or full stop).
    int MixedCost1210(std::wstring_view kana, bool afterWord) const {
        const size_t e = std::min(kana.find_first_of(L"、。！？!?"), (size_t)30);
        std::wstring r = afterWord ? L"A" : L"";
        r += kana.substr(0, e);
        if (r.empty()) return 0;
        StatResult out;
        StatLattice lat;
        return StatDecode(r, out, lat) ? lat.BestCost() : 60000;
    }
    // (slip: every capital begins a Japanese word) Asked twice for every key: IsLikelyEnglish() and TryMixedSentenceConvert().
    bool SplitMixed1210(const std::wstring& raw, std::vector<MixedPart>& parts, bool* slip = nullptr) const {
        if (_split.raw != raw || !tuneExtra.empty()) {
            _split.ok = SplitWords1210(raw, _split.parts, &_split.slip);
            _split.raw = raw;
        }
        parts = _split.parts;
        if (slip) *slip = _split.slip;
        return _split.ok;
    }
    bool SplitWords1210(const std::wstring& raw, std::vector<MixedPart>& parts, bool* slip) const {
        const size_t n = raw.size();
        *slip = false;
        parts.clear();
        if (n > 160) return false;
        const auto upper = [&](size_t i) { return i < n && raw[i] >= L'A' && raw[i] <= L'Z'; };
        const auto lower = [&](size_t i) { return i < n && raw[i] >= L'a' && raw[i] <= L'z'; };
        const auto digit = [&](size_t i) { return i < n && raw[i] >= L'0' && raw[i] <= L'9'; };
        if (raw.find_first_of(L"@\\_ ") != std::wstring::npos || raw.find(L"://") != std::wstring::npos || raw.find(L"www.") != std::wstring::npos) return false;
        // where English words can begin
        std::vector<size_t> heads;
        for (size_t i = 0; i < n; ++i) if (upper(i) && !upper(i - 1)) heads.push_back(i - AddyMixed::SmallHead(raw, i));
        if (heads.empty()) return false;
        const int wordCost = Tune(L"mixWord", 4500), shortCost = Tune(L"mixShort", 6000), unknownCost = Tune(L"mixUnknown", 5000), perLetter = Tune(L"mixPerLetter", 1100), letterCost = Tune(L"mixLetter", 3000);
        std::wstring kana;
        bool anyEn = false, anyJp = false;
        size_t jpFrom = 0; // the Japanese before the next English word begins here
        const auto addJp = [&](size_t a, size_t b) {
            if (a >= b) return true;
            if (!MixedKana1210(std::wstring_view(raw).substr(a, b - a), kana)) return false;
            if (!parts.empty() && !parts.back().first) parts.back().second += kana; else parts.emplace_back(false, kana);
            for (const wchar_t c : kana) if (StatLattice::IsHiragana(c)) anyJp = true;
            return true;
        };
        for (size_t h = 0; h < heads.size(); ++h) {
            const size_t i = heads[h], next = h + 1 < heads.size() ? heads[h + 1] : n;
            if (i < jpFrom) continue;                  // inside the word before it (Wi-Fi)
            size_t cap = i;
            while (cap < n && !upper(cap)) ++cap;      // (iPhone: the capital)
            size_t caps = cap;
            while (upper(caps)) ++caps;                // the capitals from there
            size_t run = caps;
            while (lower(run)) ++run;                  // and the small letters after them
            // Wi-Fi, GPT-4, X-Men: the mark and what follows belong to the word
            if (run > i && run + 1 < n && (raw[run] == L'-' || raw[run] == L'.' || raw[run] == L'&' || raw[run] == L'/') && (upper(run + 1) || digit(run + 1)) && (caps - cap >= 2 || run - i <= 3)) {
                if (!addJp(jpFrom, i)) return false;
                size_t e = run + 1;
                if (digit(e)) while (digit(e)) ++e;
                parts.emplace_back(true, raw.substr(i, e - i));
                anyEn = true;
                jpFrom = e;
                continue;                              // (Fi begins at the next head)
            }
            // TikTok, PowerPoint: a word with capitals inside
            size_t whole = 0;
            for (size_t j = next + 1; j <= n && j - i <= 14 && (upper(j - 1) || lower(j - 1)); ++j) {
                if (!AddyMixed::CommonEnglish(ToLower(raw.substr(i, j - i)))) continue;
                size_t z = j;
                while (z < n && !upper(z)) ++z;
                if (MixedKana1210(std::wstring_view(raw).substr(j, z - j), kana)) whole = j;
            }
            if (whole) {
                if (!addJp(jpFrom, i)) return false;
                parts.emplace_back(true, raw.substr(i, whole - i));
                anyEn = true;
                jpFrom = whole;
                continue;
            }
            size_t bestEnd = 0;
            int best = 1 << 28;
            const auto rest = [&](size_t j, int& cost) {
                if (j >= next) { cost = MixedCost1210(L"", true); return true; }
                if (!MixedKana1210(std::wstring_view(raw).substr(j, next - j), kana)) return false;
                cost = MixedCost1210(kana, true);
                return true;
            };
            int c = 0;
            if (caps - cap == 1 && cap == i && digit(caps)) { // A4, B5: a letter with its number
                size_t e = caps;
                while (digit(e)) ++e;
                if (rest(e, c)) { best = c; bestEnd = e; }
            } else if (caps - cap >= 2) {              // PC, LINE: the word is the capitals ...
                if (rest(caps, c)) { best = c; bestEnd = caps; }
                for (size_t j = caps + 2; j <= run; ++j) {  // ... or the last capital begins another word (AIChat)
                    const std::wstring w = ToLower(raw.substr(caps - 1, j - caps + 1));
                    if (!AddyMixed::CommonEnglish(w) || !rest(j, c)) continue;
                    if (c + 1500 < best) { best = c + 1500; bestEnd = j; }
                }
            } else {
                std::wstring all;
                const bool japanese = MixedKana1210(std::wstring_view(raw).substr(i, next - i), all) && all[0] != L'ん'; // the capital may be a slip (Kyouha; not Xnitoukou)
                bool common = false, sure = false, loose = false;
                for (size_t j = cap + 1; j <= run; ++j) {
                    const std::wstring w = ToLower(raw.substr(i, j - i));
                    int s;
                    const bool known = AddyMixed::CommonEnglish(w) || GetCanonicalEnglishCase(w) != w;
                    if (w.size() >= 2 && known) s = 0;
                    else if (w.size() == 1) {          // Tシャツ, Aさん, 3D
                        if (j < next && !MixedKana1210(std::wstring_view(raw).substr(j, next - j), kana)) continue;
                        if (!(digit(i - 1) && i > 0) && japanese && !(j < next && AddyMixed::AfterLetter(kana))) continue;
                        if (j < next && !StatLattice::IsHiragana(kana[0]) && !digit(j)) { if (raw[j] == L'-') continue; }
                        sure = j < next && AddyMixed::AfterLetter(kana, true); // A組の, O型です: no slip
                        s = sure ? 0 : letterCost;
                    }
                    else if (j == run && upper(run)) s = Tune(L"mixInner", 2500); // DeepSeek: small letters up to the next capital (but Switch|を|TV)
                    else if (w.size() >= 2 && IsEnglishWord(w)) s = w.size() >= 4 ? wordCost : shortCost;
                    else if (w.size() >= 3 && (w.size() <= 14 || j == run)) s = unknownCost + perLetter * (int)w.size();
                    else continue;
                    if (s >= best || !rest(j, c)) continue;
                    // (Ramen is not Ram|en, Mercari not Merc|ari)
                    const bool odd = j < next && w.size() >= 2 && !AddyMixed::AfterWord(kana) && (known || IsEnglishWord(w) ? japanese && w.size() < 4 : true);
                    if (odd) s += Tune(L"mixLoose", 2500);
                    if (s + c < best) { best = s + c; bestEnd = j; common = known && w.size() >= 4; loose = odd; }
                }
                if (sure && rest(cap + 1, c)) { best = c; bestEnd = cap + 1; }
                else if (bestEnd && japanese) {
                    const bool sureWord = common && (bestEnd >= next || (MixedKana1210(std::wstring_view(raw).substr(bestEnd, next - bestEnd), kana) && AddyMixed::AfterWord(kana)));
                    if (!sureWord && MixedCost1210(all, false) + Tune(L"mixJapanese", 2000) + (common ? Tune(L"mixCommon", 1500) : 0) < best) bestEnd = 0; // (Todo|いた箱を is 届いた, but Piano|教室)
                }
                if (bestEnd && loose && i == 0 && next == n && run == n && n <= (size_t)Tune(L"mixName", 10)) { // a single word: as it was typed
                    *slip = true;
                    return false;
                }
            }
            if (!bestEnd) {
                if (caps - cap < 2 && MixedKana1210(std::wstring_view(raw).substr(i, next - i), kana)) continue; // Japanese after all
                return false;
            }
            if (!addJp(jpFrom, i)) return false;
            parts.emplace_back(true, raw.substr(i, bestEnd - i));
            anyEn = true;
            jpFrom = bestEnd;
        }
        if (!addJp(jpFrom, n)) return false;
        *slip = !anyEn && anyJp;
        return anyEn && anyJp;
    }
    // Japanese with capitals that begin no English word. A single noun and a name stay as they were typed: Toyota, Matsumotokiyoshi.
    bool Slip1210(const std::wstring& raw) const {
        if (!Mixed1210(4) || raw.size() < 6 || IsEnglishWord(raw)) return false;
        std::vector<MixedPart> parts;
        bool slip = false;
        SplitMixed1210(raw, parts, &slip);
        if (!slip || parts.size() != 1) return false;
        const std::wstring kana = parts[0].second.substr(0, 40);
        StatResult r;
        StatLattice lat;
        if (kana.size() < 5 || !StatDecode(kana, r, lat, false)) return false;
        using D = MappedStatDict;
        size_t nouns = 0, names = 0;
        for (const auto& w : r.words) {
            const uint8_t g = _mappedStat.GroupOf(w.lid);
            if (g == D::G_PROPER) ++names; else if (g == D::G_NOUN || g == D::G_SAHEN || g == D::G_NA_ADJ || g == D::G_ADV_NOUN || g == D::G_PRONOUN) ++nouns; else return true;
        }
        return nouns >= 1 && nouns + names >= 2;
    }

    // What SegmentIntoClauses() found out about the sentence: put aside while another one is converted.
    struct SentenceState {
        std::vector<std::pair<std::wstring, std::wstring>> hints, digits;
        std::vector<std::wstring> list;
        std::unordered_set<std::wstring> nums;
        ULONGLONG tick = 0;
        bool solo = false, rankOpen = false, rankSolo = false;
        std::vector<std::wstring> shortText;
    };
    SentenceState TakeSentence1210() {
        return { std::move(_clauseHints), std::move(_digitHints), std::move(_clauseList), std::move(_numClauses),
                 _clauseHintsTick, _soloReplaced, _rankOpen, _rankSolo, std::move(_shortText135) };
    }
    void PutSentence1210(SentenceState& s) {
        _clauseHints = std::move(s.hints); _digitHints = std::move(s.digits); _clauseList = std::move(s.list); _numClauses = std::move(s.nums);
        _clauseHintsTick = s.tick; _soloReplaced = s.solo;
        _rankOpen = s.rankOpen; _rankSolo = s.rankSolo;
        _shortText135 = std::move(s.shortText);
    }

    // v1.2.10 (ADDY_TUNE recut1210; 0 = as v1.2.9): one clause by itself, mostly one that the user cut anew (Shift + arrow keys).
    // Until v1.2.9 its first candidate was what the dictionaries had for the whole reading; now it is read like a sentence of its own
    // after `before` (the text up to it; prevContext: the clause before it). The other candidates stay as they were.
    std::vector<CandidateItem> ConvertClause(const std::wstring& reading, const std::wstring& rawAscii, bool useMsImeFallback, bool autoEnglishMix, int maxCandidates,
                                             bool autoCorrectTypo, bool enableLearning, bool enablePrediction, bool enableDynamicConvert,
                                             const std::wstring& prevContext, const std::wstring& before = L"", const std::wstring& beforeReading = L"") {
        const auto whole = [&](size_t index = std::wstring::npos) { return Convert(reading, rawAscii, useMsImeFallback, autoEnglishMix, maxCandidates, autoCorrectTypo, enableLearning, enablePrediction, enableDynamicConvert, prevContext, index); };
        if (!_mappedStat.IsOpen() || !Tune(L"recut1210", 1) || autoEnglishMix || rawAscii != reading || reading.size() < 2) return whole();
        if (!_clauseHints.empty() && GetTickCount64() - _clauseHintsTick < 120000) {
            // After a recut the client already sends the pieces to the left.
            // Use their longest matching suffix to distinguish equal readings,
            // including when the preceding candidate was changed manually.
            size_t index = std::wstring::npos, best = 0;
            for (size_t i = 0; i < _clauseList.size(); ++i) {
                if (_clauseList[i] != reading) continue;
                size_t matched = 0;
                std::wstring_view left(beforeReading);
                for (size_t k = i; k > 0 && !left.empty(); --k) {
                    const size_t split = left.rfind(kPiece);
                    if (left.substr(split == std::wstring_view::npos ? 0 : split + 1) != _clauseList[k - 1]) break;
                    matched += 2;
                    if (split == std::wstring_view::npos) break;
                    left = left.substr(0, split);
                }
                if (i && !prevContext.empty())
                    if (const auto* h = HintAt134(i - 1); h && *h == prevContext) ++matched;
                if (index == std::wstring::npos || matched > best) { index = i; best = matched; }
            }
            if (index != std::wstring::npos) return whole(index);
        }
        SentenceState keep = TakeSentence1210();
        SetLeft(before.empty() ? prevContext : before, before.empty() ? std::wstring() : beforeReading);
        const std::vector<std::wstring> clauses = SegmentIntoClauses(reading, useMsImeFallback, enableLearning);
        std::wstring text;
        if (clauses.size() >= 2) {
            std::wstring ctx = prevContext;
            for (size_t i = 0; i < clauses.size(); ++i) {
                const auto& c = clauses[i];
                const std::vector<CandidateItem> v = Convert(c, c, useMsImeFallback, false, 9, autoCorrectTypo, enableLearning, false, false, ctx, i);
                ctx = v.empty() ? c : v[0].text;
                text += ctx;
            }
            _clauseList = { reading };
            _shortText135.clear();
            _clauseHints = { { reading, text } };
            _digitHints.clear();
            if (ContainsAnyDigit(reading)) _digitHints = _clauseHints;
            _numClauses.clear();
            _clauseHintsTick = GetTickCount64();
        }
        // The recut can still be a complete clause after a commit. Index 0
        // lets the continuation model compare the same paths as a batch.
        const bool single = !UseLeft().empty() && clauses.size()==1 && clauses.front()==reading;
        std::vector<CandidateItem> result = single ? whole(0) : whole();
        ClearLeft();
        PutSentence1210(keep);
        if (text.empty() || (!result.empty() && result[0].text == text)) return result;
        // Convert has already applied the user's preferences. Do not put
        // a suppressed compound back on top when rebuilding a clause.
        bool pinned = false;
        if (const auto pref = _candPrefs.find(reading); pref != _candPrefs.end()) {
            for (const auto& p : pref->second) {
                if (p.first == text) {
                    if (p.second < 0) return result;
                    pinned = p.second > 0;
                } else if (p.second > 0) {
                    return result;
                }
            }
        }
        if (!pinned && !result.empty() && (result[0].isUserWord || result[0].isLearned || result[0].annotation == L"固定"))
            return result;
        size_t k = 0;
        while (k < result.size() && result[k].text != text) ++k;
        CandidateItem it = k < result.size() ? std::move(result[k]) : CandidateItem{ text, L"文脈", false, false, false, false };
        if (k < result.size()) result.erase(result.begin() + (std::ptrdiff_t)k);
        result.insert(result.begin(), std::move(it));
        if ((int)result.size() > std::max(maxCandidates, 9)) result.pop_back();
        return result;
    }

    bool ConvertMixed1210(const std::vector<MixedPart>& parts, bool useMsImeFallback, std::wstring& outCanonical, std::wstring& outExactCase, bool enableLearning) {
        std::wstring reading;
        for (const auto& p : parts) reading += p.first ? GetCanonicalEnglishCase(p.second) : p.second;
        if (reading.empty() || reading.size() > StatLattice::kMaxReading) return false;
        // (Convert() asks for this sentence while it converts it: what belongs to the sentence around is kept)
        SentenceState keep = TakeSentence1210();
        std::wstring text, before;
        const std::vector<std::wstring> clauses = SegmentIntoClauses(reading, useMsImeFallback, enableLearning);
        for (size_t i = 0; i < clauses.size(); ++i) {
            const auto& r = clauses[i];
            std::wstring t;
            bool latin = false;
            for (const wchar_t c : r) latin |= StatLattice::IsAsciiAlpha(c);
            if (latin) for (const auto* list : { &_digitHints, &_clauseHints }) { // (iPhone15を: with the digits as typed)
                if (const auto* h = HintAt134(i, list == &_digitHints)) t = *h;
                if (!t.empty()) break;
            }
            if (t.empty()) {
                const std::vector<CandidateItem> v = Convert(r, r, useMsImeFallback, false, 9, false, enableLearning, false, false, before, i);
                t = v.empty() ? r : v[0].text;
            }
            for (wchar_t& c : t) if ((c >= 0xFF21 && c <= 0xFF3A) || (c >= 0xFF41 && c <= 0xFF5A) || (c >= 0xFF10 && c <= 0xFF19)) c = (wchar_t)(c - 0xFEE0); // (MS-IME: Ｅｘｃｅｌ)
            if (!before.empty() && StatLattice::IsAsciiAlpha(before.back()) && (before.size() == 1 || !StatLattice::IsAsciiAlpha(before[before.size() - 2])))
                AddyMixed::PolishAfterLetter(r, t);
            text += t;
            before = t;
        }
        PutSentence1210(keep);
        // the numbers must stand in the result as they were typed, and so must every English word
        for (size_t i = 0, at = 0; i < reading.size(); ++i) {
            size_t e = i;
            while (e < reading.size() && reading[e] >= L'0' && reading[e] <= L'9') ++e;
            if (e == i) continue;
            const size_t found = text.find(reading.substr(i, e - i), at);
            if (found == std::wstring::npos) return false;
            at = found + (e - i);
            i = e;
        }
        std::wstring exact;
        size_t from = 0;
        for (const auto& p : parts) {
            if (!p.first) continue;
            const std::wstring w = GetCanonicalEnglishCase(p.second);
            const size_t at = text.find(w, from);
            if (at == std::wstring::npos) return false;
            exact.append(text, from, at - from);
            exact += p.second;
            from = at + w.size();
        }
        exact.append(text, from, std::wstring::npos);
        outCanonical = std::move(text);
        outExactCase = std::move(exact);
        return true;
    }

    bool TryMixedSentenceConvert(
        const std::wstring& rawAscii,
        bool useMsImeFallback,
        std::wstring& outCanonical,
        std::wstring& outExactCase,
        bool enableLearning = true) {

        size_t n = rawAscii.size();
        if (Mixed1210(1) && n >= 3 && !IsEnglishWord(rawAscii)) {
            const ULONGLONG now = GetTickCount64();
            const int kind = (useMsImeFallback ? 1 : 0) + (enableLearning ? 2 : 0);
            if (_mixed.raw != rawAscii || _mixed.kind != kind || now - _mixed.tick > 3000) {
                std::vector<MixedPart> parts;
                std::wstring canonical, exact;
                bool slip = false;
                const bool ok = SplitMixed1210(rawAscii, parts, &slip) && ConvertMixed1210(parts, useMsImeFallback, canonical, exact, enableLearning);
                _mixed = { rawAscii, kind, ok, canonical, exact, now, slip && Mixed1210(4) };
            }
            if (_mixed.ok) { outCanonical = _mixed.canonical; outExactCase = _mixed.exact; return true; }
            if (_mixed.slip) return false;
        }
        if (n < 3 || n > 80) return false;

        // Fast O(N) short-circuit for pure Japanese romaji (no uppercase, no digits, cleanly converts to Hiragana
        // and contains no short lowercase tech triggers -> skip O(N^2) mixed DP completely!)
        bool anyUpperOrDigit = false;
        for (wchar_t c : rawAscii) {
            if ((c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9')) { anyUpperOrDigit = true; break; }
        }
        bool wholeCleanJp = false;
        if (!anyUpperOrDigit) {
            std::wstring tmpK;
            if (_romajiHelper.ConvertsCleanlyToKana(rawAscii, tmpK)) {
                wholeCleanJp = true;
                // Only proceed if a known short vowel-rich tech word appears as substring (e.g. api, java, code, addy, gemini)
                static const wchar_t* kFastTechHints[] = {
                    L"api", L"java", L"ruby", L"node", L"code", L"line", L"mail", L"wiki", L"zoom", L"meta", L"gemini", L"cuda", L"addy", L"ios", L"mac"
                };
                bool hasHint = false;
                for (const wchar_t* h : kFastTechHints) {
                    if (rawAscii.find(h) != std::wstring::npos) { hasHint = true; break; }
                }
                if (!hasHint) return false;
            }
        }

        // If entire string is a single English word, let standalone English handle it
        if (IsEnglishWord(rawAscii)) return false;

        static const std::unordered_set<std::wstring> kShortTechEn = {
            L"api", L"url", L"ime", L"sql", L"css", L"html", L"json", L"xml", L"yaml",
            L"git", L"ssh", L"npm", L"pip", L"cpu", L"gpu", L"ram", L"ssd", L"usb",
            L"llm", L"mcp", L"sdk", L"ide", L"cli", L"gui", L"aws", L"gcp",
            L"ios", L"mac", L"app", L"web", L"dev", L"bug", L"fix", L"log", L"pdf", L"png", L"jpg",
            L"java", L"ruby", L"node", L"code", L"line", L"mail", L"wiki", L"zoom", L"meta", L"gemini", L"cuda", L"addy"
        };

        auto isStrongEnSpan = [&](size_t i, size_t j, int& outCost) -> bool {
            size_t len = j - i;
            if (len < 2 || len > 28) return false;
            std::wstring sub = rawAscii.substr(i, len);
            std::wstring lower = ToLower(sub);

            bool hasUpper = false, allUpper = true, hasDigit = false, allAlpha = true;
            for (wchar_t c : sub) {
                if (c >= L'A' && c <= L'Z') hasUpper = true;
                else allUpper = false;
                if (c >= L'0' && c <= L'9') { hasDigit = true; allAlpha = false; }
                else if (!((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z'))) {
                    allAlpha = false;
                    if (c != L'.' && c != L'-' && c != L'_' && c != L'#') return false;
                }
            }

            // pre.13 sim: when the whole input is clean lowercase Japanese romaji, only a curated tech word
            // at the very start followed by a particle may pop out as English ("javanokoudo" -> "javaの…").
            // Mid-sentence collisions ("masunode", "hajimeta", "omachi", "tenpushimasu") stay Japanese.
            if (wholeCleanJp) {
                if (i != 0 || !kShortTechEn.count(lower) || j + 2 > n) return false;
                std::wstring nxt2 = rawAscii.substr(j, 2);
                if (!(nxt2 == L"no" || nxt2 == L"wo" || nxt2 == L"ni" || nxt2 == L"de" ||
                      nxt2 == L"ha" || nxt2 == L"ga" || nxt2 == L"mo")) return false;
                outCost = 175 - (int)len * 34;
                return true;
            }

            // A. Known CamelCase brand starting with lowercase (iPhone, iPad, macOS, iOS)
            if (lower == L"iphone" || lower == L"ipad" || lower == L"macos" || lower == L"ios") {
                if (hasUpper) { outCost = 100 - (int)len * 35; return true; }
            }

            // B. All-caps acronym (API, URL, IME, AI, PC, GPU, LLM) - must not split adjacent uppercase
            if (allUpper && len >= 2) {
                if (i > 0 && rawAscii[i - 1] >= L'A' && rawAscii[i - 1] <= L'Z') return false;
                if (j < n && rawAscii[j] >= L'A' && rawAscii[j] <= L'Z') return false;
                outCost = 110 - (int)len * 35;
                return true;
            }

            // C. Alphanumeric / version token (v1.0.1, Windows11, GPT4, mp4)
            if (hasDigit && len >= 2 &&
                ((sub.back() >= L'0' && sub.back() <= L'9') || (sub.back() >= L'A' && sub.back() <= L'Z'))) {
                // Don't split adjacent digits
                if (j < n && ((rawAscii[j] >= L'0' && rawAscii[j] <= L'9') || rawAscii[j] == L'.')) return false;
                if (i > 0 && ((rawAscii[i - 1] >= L'0' && rawAscii[i - 1] <= L'9') || rawAscii[i - 1] == L'.')) return false;
                // Prefix before digit must be uppercase (Windows11, GPT4) or version 'v'+digit (v1.0.2)
                if ((sub[0] >= L'A' && sub[0] <= L'Z') ||
                    (sub[0] == L'v' && len >= 2 && sub[1] >= L'0' && sub[1] <= L'9')) {
                    outCost = 105 - (int)len * 32;
                    return true;
                }
            }

            // D. ATOK-style Uppercase-start English word (Windows, GitHub, Python, Push, Addy)
            if (allAlpha && sub[0] >= L'A' && sub[0] <= L'Z' && len >= 2) {
                if (i > 0 && rawAscii[i - 1] >= L'A' && rawAscii[i - 1] <= L'Z') return false;
                if (IsEnglishWord(lower) || kShortTechEn.count(lower) || GetCanonicalEnglishCase(lower) != lower) {
                    outCost = 120 - (int)len * 38;
                    return true;
                }
            }

            // E. Meltype-style lowercase English word (google, python, github, docker, push, pull, search, script...)
            // Key anti-false-positive invariant: MUST NOT convert cleanly to Japanese romaji!
            if (allAlpha && !hasUpper && len >= 4 && IsEnglishWord(lower)) {
                std::wstring tmpKana;
                if (!_romajiHelper.ConvertsCleanlyToKana(lower, tmpKana)) {
                    outCost = 160 - (int)len * 36;
                    // Strong Japanese particle & verb-ending boundary bonus (prevents "google"+"de" -> "googled"+"e",
                    // and optimizes "push"+"suru" -> "pushする", "build"+"shita" -> "buildした", "commit"+"suru" -> "commitする"!)
                    if (j + 2 <= n) {
                        std::wstring nxt2 = ToLower(rawAscii.substr(j, 2));
                        if (nxt2 == L"de" || nxt2 == L"wo" || nxt2 == L"ni" || nxt2 == L"no" ||
                            nxt2 == L"ha" || nxt2 == L"ga" || nxt2 == L"to" || nxt2 == L"mo" ||
                            nxt2 == L"su" || nxt2 == L"sh" || nxt2 == L"si") {
                            outCost -= 95;
                        }
                    }
                    if (GetCanonicalEnglishCase(lower) != lower) {
                        outCost -= 40; // Prefer canonical brand/tech word over accidental inflected collision
                    }
                    return true;
                }
            }

            // F. Curated short/brand tech words in lowercase (e.g. api, git, sql, gemini, addy, java, code)
            // Require clean boundary (start/end or adjacent to particle/uppercase) to prevent Japanese collisions
            if (allAlpha && !hasUpper && kShortTechEn.count(lower)) {
                bool goodBoundary = (i == 0 || j == n);
                if (!goodBoundary && j + 2 <= n) {
                    std::wstring nxt2 = ToLower(rawAscii.substr(j, 2));
                    if (nxt2 == L"no" || nxt2 == L"wo" || nxt2 == L"ni" || nxt2 == L"de" ||
                        nxt2 == L"ha" || nxt2 == L"ga" || nxt2 == L"to" || nxt2 == L"mo" ||
                        nxt2 == L"ka" || nxt2 == L"ma" || nxt2 == L"su") {
                        goodBoundary = true;
                    }
                }
                if (goodBoundary) {
                    outCost = 175 - (int)len * 34;
                    return true;
                }
            }

            return false;
        };

        // Joint DP over [0..n] with state 0=start, 1=prev was JP, 2=prev was EN
        const int INF = 1000000000;
        struct SpanCell {
            int cost = 1000000000;
            size_t prevPos = 0;
            int prevType = 0;
            bool isEn = false;
            bool hasEn = false;
            bool hasJp = false;
        };
        std::vector<std::array<SpanCell, 3>> dp(n + 1);
        dp[0][0].cost = 0;

        for (size_t i = 0; i < n; ++i) {
            bool reachable = (dp[i][0].cost < INF || dp[i][1].cost < INF || dp[i][2].cost < INF);
            if (!reachable) continue;

            // Try EN spans [i..j)
            size_t maxEn = std::min(n, i + 28);
            for (size_t j = i + 2; j <= maxEn; ++j) {
                int enCost = 0;
                if (!isStrongEnSpan(i, j, enCost)) continue;
                for (int pt = 0; pt < 3; ++pt) {
                    if (dp[i][pt].cost >= INF) continue;
                    int trans = (pt == 2) ? ((rawAscii[i] >= L'A' && rawAscii[i] <= L'Z') ? 40 : 260) : 0; // Allow CamelCase multi-word EN (GoogleChrome, GitHubActions)
                    int tot = dp[i][pt].cost + trans + enCost;
                    if (tot < dp[j][2].cost) {
                        dp[j][2] = { tot, i, pt, true, true, dp[i][pt].hasJp };
                    }
                }
            }

            // Try JP romaji spans [i..j) (only lowercase ASCII + '-')
            if ((rawAscii[i] >= L'a' && rawAscii[i] <= L'z') || rawAscii[i] == L'-') {
                size_t maxJp = std::min(n, i + 36);
                for (size_t j = i + 1; j <= maxJp; ++j) {
                    wchar_t c = rawAscii[j - 1];
                    if (!((c >= L'a' && c <= L'z') || c == L'-')) break;
                    std::wstring sub = rawAscii.substr(i, j - i);
                    std::wstring kana;
                    if (!_romajiHelper.ConvertsCleanlyToKana(sub, kana) || kana.empty()) continue;
                    // Cost for JP span: low enough to win over junk, higher than true EN word so EN pops out cleanly
                    int jpCost = 180 + (int)kana.size() * 18;
                    for (int pt = 0; pt < 3; ++pt) {
                        if (dp[i][pt].cost >= INF) continue;
                        if (pt == 1) continue; // Don't split consecutive JP spans; cover as one JP span!
                        int tot = dp[i][pt].cost + jpCost;
                        if (tot < dp[j][1].cost) {
                            dp[j][1] = { tot, i, pt, false, dp[i][pt].hasEn, true };
                        }
                    }
                }
            }
        }

        // Choose best ending state that has BOTH at least 1 EN span and at least 1 JP span
        int bestType = -1;
        int bestCost = INF;
        for (int t = 1; t <= 2; ++t) {
            if (dp[n][t].cost < bestCost && dp[n][t].hasEn && dp[n][t].hasJp) {
                bestCost = dp[n][t].cost;
                bestType = t;
            }
        }
        if (bestType < 0) return false;

        struct Seg { size_t s, e; bool isEn; };
        std::vector<Seg> segs;
        size_t pos = n;
        int t = bestType;
        while (pos > 0) {
            const auto& cell = dp[pos][t];
            segs.push_back({ cell.prevPos, pos, cell.isEn });
            pos = cell.prevPos;
            t = cell.prevType;
        }
        std::reverse(segs.begin(), segs.end());

        if (Mixed1210(2)) {
            std::vector<MixedPart> parts;
            for (const auto& sg : segs) {
                std::wstring sub = rawAscii.substr(sg.s, sg.e - sg.s), kana;
                if (!sg.isEn) { _romajiHelper.ConvertsCleanlyToKana(sub, kana); sub = kana; }
                parts.emplace_back(sg.isEn, sub);
            }
            if (ConvertMixed1210(parts, useMsImeFallback, outCanonical, outExactCase, enableLearning)) return true;
        }
        outCanonical.clear();
        outExactCase.clear();
        for (const auto& sg : segs) {
            std::wstring sub = rawAscii.substr(sg.s, sg.e - sg.s);
            if (sg.isEn) {
                outCanonical += GetCanonicalEnglishCase(sub);
                outExactCase += sub;
            } else {
                std::wstring kana;
                _romajiHelper.ConvertsCleanlyToKana(sub, kana);
                std::wstring jpConv = ConvertJpSpanSmart(kana, useMsImeFallback, sg.s > 0);
                outCanonical += jpConv;
                outExactCase += jpConv;
            }
        }
        return !outCanonical.empty();
    }

    bool TryMixedSegmentConvert(const std::wstring& rawAscii, bool useMsImeFallback, std::wstring& outMixed) {
        std::wstring exact;
        return TryMixedSentenceConvert(rawAscii, useMsImeFallback, outMixed, exact);
    }

    // Split a sentence reading into individual word/clause readings for Space-key clause conversion!
    // Addy's own whole-sentence path grouped into natural bunsetsu (content word + trailing particles / auxiliaries).
    static void GroupViterbiClauses(const std::vector<ViterbiNode>& vpath, std::vector<std::wstring>& clauses,
                                    std::vector<std::wstring>& surfs) {
        clauses.clear();
        surfs.clear();
        std::wstring cur, curSurf;
        int prevKind = 0;
        for (const auto& nd : vpath) {
            bool attachToPrev = !cur.empty() && (
                nd.kind == 3 || nd.kind == 4 ||
                (nd.kind == 5 && prevKind == 5)
            );
            if (attachToPrev) {
                cur += nd.reading;
                curSurf += nd.surface;
            } else {
                if (!cur.empty()) {
                    clauses.push_back(cur);
                    surfs.push_back(curSurf);
                }
                cur = nd.reading;
                curSurf = nd.surface;
            }
            prevKind = nd.kind;
        }
        if (!cur.empty()) { clauses.push_back(cur); surfs.push_back(curSurf); }
    }

    // v1.2.1 hybrid: the statistical model re-reads Addy's own rendering (`clauses` / `surfs`, from
    // GroupViterbiClauses) and replaces the regions it finds clearly worse than its own (運動か伊野尾弁当 ->
    // 運動会のお弁当), keeping Addy's tuned spellings elsewhere. This is the result of the MS-IME-off path, and the
    // "A" of the three-way arbitration when MS-IME is on.
    // Returns 1 = done, 0 = not applicable (Addy's own rendering stays as it is), -1 = Addy's clauses do not cover
    // the reading (the model alone decides).
    int AddyHybrid(const std::wstring& reading, const std::vector<ViterbiNode>& vpath, const StatResult& stat,
                   const StatLattice& statLat, bool oldHasUser, std::vector<std::wstring>& clauses,
                   std::vector<std::wstring>& surfs, std::vector<char>* lockedOut = nullptr,
                   std::vector<char>* replacedOut = nullptr) {
        if (vpath.empty()) return 0;
        // The whole reading is ONE word of Addy's own lattice: a single-word conversion, no sentence context.
        // (Locking Addy's buzzword / net dictionary words inside sentences was tried and cost 16 sentences of
        // 30,400: those dictionaries also match parts of ordinary phrases.)
        const bool wholeWord = vpath.size() == 1;
        const bool wholeWordKeepUnknown = wholeWord && statTuning.singleWordPolicy >= 1;
        // ... and that word is an entry of Addy's buzzword / net dictionaries (あるはら -> アルハラ): it is that word.
        const bool wholeCurated = wholeWord && statTuning.singleWordPolicy >= 1 && (vpath[0].ctx & 24) != 0;
        if (oldHasUser || wholeCurated || (wholeWord && statTuning.singleWordPolicy >= 2)) return 0;
        size_t total = 0;
        for (const auto& c : clauses) total += c.size();
        if (total != reading.size() || clauses.size() != surfs.size()) return -1;
        std::vector<char> locked(reading.size() + 1, 0), curated(reading.size() + 1, 0);
        // The lock protects the word itself. Where the model writes the same word (帰ったラオ|皿を洗う vs
        // 帰ったら|お皿を洗う) there is nothing to protect, and the rest of the region is the model's to judge.
        auto statKeeps = [&](const ViterbiNode& nd) {
            std::wstring cover;
            for (const auto& w : stat.words) {
                if (w.end <= nd.start) continue;
                if (w.start >= nd.end) break;
                cover += w.surface;
            }
            return !nd.surface.empty() && cover.find(nd.surface) != std::wstring::npos;
        };
        for (const auto& nd : vpath) {
            if (!nd.ctx) continue;
            if ((statTuning.lockContextWords & nd.ctx & ~4) && !statKeeps(nd)) {
                for (size_t pos = nd.start; pos < nd.end && pos < locked.size(); ++pos) locked[pos] = 1;
            }
            if (nd.ctx & 4) {
                for (size_t pos = nd.start; pos < nd.end && pos < curated.size(); ++pos) curated[pos] = 1;
            }
        }
        ArbitrateMsWithStat(reading, clauses, surfs, stat, statLat, RankOn() ? std::min(statTuning.overrideMarginAddy, Tune(L"rankNeed", 150)) : statTuning.overrideMarginAddy, statTuning.addyFilters,
                            statTuning.overrideUnreachableAddy && !wholeWordKeepUnknown, &locked,
                            statTuning.keepCuratedNotation ? &curated : nullptr, replacedOut, &curated);
        if (lockedOut) lockedOut->swap(locked);
        return 1;
    }

    bool TriArbitrationOn() const {
        return triLogOn || statTuning.triMarginAgree < (1 << 29) || statTuning.triMarginOwn < (1 << 29) ||
               statTuning.triMarginStat < (1 << 29) ||
               statTuning.triUnreachable != 0 || statTuning.triTrustContext != 0 || statTuning.triResegment != 0;
    }

    // MS-IME 併用, three-way arbitration (see StatTuning::triMarginAgree). `ms*` = MS-IME's clauses, `ad*` = Addy's
    // own result (AddyHybrid), `own*` = Addy's own lattice before the model corrected it, `adReplaced` = positions
    // where the model replaced Addy's own rendering, `adLocked` = Addy's context-table words.
    void ArbitrateMsWithAddy(const std::wstring& reading, std::vector<std::wstring>& msClauses,
                             std::vector<std::wstring>& msSurf, const std::vector<std::wstring>& adClauses,
                             const std::vector<std::wstring>& adSurf, const std::vector<std::wstring>& ownClauses,
                             const std::vector<std::wstring>& ownSurf, const std::vector<char>& adReplaced,
                             const std::vector<char>& adLocked, const StatResult& stat, const StatLattice& lat) {
        if (triLogOn) triLog.clear();
        const size_t n = reading.size();
        if (msClauses.size() != msSurf.size() || adClauses.size() != adSurf.size() || stat.words.empty()) return;
        std::vector<char> msCut(n + 1, 0), adCut(n + 1, 0), ownCut(n + 1, 0), wordCut(n + 1, 0);
        size_t p = 0;
        for (const auto& c : msClauses) { p += c.size(); if (p > n) return; msCut[p] = 1; }
        if (p != n) return;
        p = 0;
        for (const auto& c : adClauses) { p += c.size(); if (p > n) return; adCut[p] = 1; }
        if (p != n) return;
        p = 0;
        ownCut[0] = 1;
        for (const auto& c : ownClauses) { p += c.size(); if (p > n) break; ownCut[p] = 1; }
        const bool ownOk = p == n && ownClauses.size() == ownSurf.size();
        for (const auto& w : stat.words) { if (w.end > n) return; wordCut[w.start] = 1; wordCut[w.end] = 1; }
        const int best = lat.BestCost();
        auto isK = [](wchar_t c) { return (c >= 0x4E00 && c <= 0x9FFF) || c == L'々'; };
        auto isH = [](wchar_t c) { return c >= 0x3041 && c <= 0x3096; };
        auto isD = [](wchar_t c) { return (c >= L'0' && c <= L'9') || (c >= 0xFF10 && c <= 0xFF19); };

        std::vector<std::wstring> outClauses, outSurf;
        size_t ci = 0, ai = 0, a = 0;
        bool changed = false;
        const bool useVote = UseOn(8, stat.segments.size(), std::min(msClauses.size(), adClauses.size())); // v1.2.10
        while (a < n) {
            size_t b = a + 1;
            while (b < n && !(msCut[b] && adCut[b])) ++b;
            const size_t ciStart = ci, aiStart = ai;
            std::wstring M, A, S, O;
            bool mKnown = true, aKnown = true;
            for (size_t pos = a; ci < msClauses.size() && pos < b; ++ci) {
                if (msSurf[ci].empty()) mKnown = false; else M += msSurf[ci];
                pos += msClauses[ci].size();
            }
            for (size_t pos = a; ai < adClauses.size() && pos < b; ++ai) {
                if (adSurf[ai].empty()) aKnown = false; else A += adSurf[ai];
                pos += adClauses[ai].size();
            }
            bool useAddy = false, addyCtx = false;
            char why = '-';
            int mM = 0, mA = 0;
            double use = 0.0; // v1.2.10: how much more unusual the usage table finds M than A
            int costDiff = 0;
            for (size_t pos = a; pos < b && pos < adLocked.size(); ++pos) if (adLocked[pos]) { addyCtx = true; break; }
            if (mKnown && aKnown && M == A && statTuning.triResegment && ai - aiStart > ci - ciStart) {
                useAddy = true;
                why = 'r';
            }
            // v1.2.7: ... and the other way round: M and A write the same text, but MS-IME cuts it into more clauses
            // (きに|なる vs きになる, しゅうがく|りょこうの|はん vs しゅうがくりょこうの|はん). The per-clause rules and the
            // collocation table were tuned on Addy's own clauses (the MS-IME-off path); on MS-IME's shorter clauses a
            // one-word clause loses its context (気に|鳴る, 旅行の|半). Take A's clauses (same text, same hints).
            if (mKnown && aKnown && M == A && (Tune(L"msc127", 1) & 1) && ci - ciStart > ai - aiStart) {
                // (not when one of A's clauses is malformed: 、や|っておくと - a clause that starts with a small kana or
                // glues a punctuation mark to a word)
                bool wellFormed = true;
                for (size_t k = aiStart; k < ai && wellFormed; ++k) {
                    const std::wstring& c = adClauses[k];
                    if (c.empty() || std::wstring_view(L"っゃゅょぁぃぅぇぉゎーん").find(c[0]) != std::wstring_view::npos) wellFormed = false;
                    if (c.size() >= 2) for (wchar_t ch : c) if (std::wstring_view(L"、。，．！？!?・「」").find(ch) != std::wstring_view::npos) { wellFormed = false; break; }
                }
                if (wellFormed) {
                    useAddy = true;
                    why = 'R';
                }
            }
            if (!mKnown && aKnown && (Tune(L"msc127", 1) & 2)) {
                useAddy = true;
                why = 'U';
            }
            if (mKnown && aKnown && M != A) {
                const bool aligned = wordCut[a] && wordCut[b];
                if (aligned) {
                    for (const auto& w : stat.words) if (w.start >= a && w.end <= b) S += w.surface;
                }
                // Addy's own lattice in this region, before the model corrected it ("" = other boundaries).
                bool replaced = false;
                for (size_t pos = a; pos < b && pos < adReplaced.size(); ++pos) if (adReplaced[pos]) { replaced = true; break; }
                if (!replaced) O = A;
                else if (ownOk && ownCut[a] && ownCut[b]) {
                    size_t pos = 0;
                    for (size_t k = 0; k < ownClauses.size(); ++k) {
                        if (pos >= a && pos < b) O += ownSurf[k];
                        pos += ownClauses[k].size();
                    }
                }
                StatResult pathM, pathA;
                const int cM = lat.ConstrainedCost(a, b, M, &pathM);
                const int cA = lat.ConstrainedCost(a, b, A, &pathA);
                mM = cM >= StatLattice::kInf ? -1 : cM - best;
                mA = cA >= StatLattice::kInf ? -1 : cA - best;
                if (useVote) {
                    // v1.2.10: with the usage table's opinion of the two texts; the better one gets margin 0 when the model
                    // knows both (only the difference counts below).
                    UseText before, after, m, ad;
                    TextAround(reading, stat, a, b, before, after);
                    if (Tune(L"useInnerArb", 3) & 2) { m = RegionText(reading, pathM.words, a, b, M); ad = RegionText(reading, pathA.words, a, b, A); }
                    else { m.Add(M); ad.Add(A); }
                    const bool capped = !Tune(L"useGroups", 1) || !SameCuts(pathM.words, pathA.words, a, b);
                    const bool byRank = RankOn() && (Tune(L"rankArb", 3) & 2) && LeftClear() && m.Known() && ad.Known() && before.Known() && after.Known(); // v1.2.11
                    use = byRank ? RankGap(before, m, ad, after) + RareCost(reading, pathM.words, pathA.words, a, b) * RankRare()
                                 : UsageCost(before, m, after, capped) - UsageCost(before, ad, after, capped) + RareCost(reading, pathM.words, pathA.words, a, b);
                    if (use != 0 && NetNameIn(reading, a, b, use > 0 ? M : A, use > 0 ? A : M)) use = byRank ? NetNameUse1211(use) : 0;
                    use += SureGap131(reading, lat, pathM.words, pathA.words, a, b, Tune(L"ms131", 100)); // v1.3.1
                    if (mM >= 0 && mA >= 0) {
                        const int diff = (int)std::lround(cM - cA + use);
                        mM = std::max(0, diff);
                        mA = std::max(0, -diff);
                    }
                }
                costDiff = cM < StatLattice::kInf && cA < StatLattice::kInf ? cM - cA : 1 << 29;
                const bool agree = aligned && A == S;
                // Who stands where:
                //   'n' Addy's own lattice and the model agree, MS-IME alone differs
                //   's' the model corrected Addy's own lattice, which differed from MS-IME too (all three differ)
                //   'm' the model corrected Addy's own lattice, which agreed with MS-IME (the model alone differs)
                //   'o' Addy's own rendering, which is not the model's best
                if (agree && !replaced) why = 'n';
                else if (replaced) why = (!O.empty() && O == M) ? 'm' : 's';
                else why = 'o';
                const int fit = RankOn() ? Tune(L"tri1211", 1) : 0; // v1.2.11: everything weighed at once (AddyTrust::ScoreMs); bits 2, 4: the two filters below too
                if (fit & 1) {
                    size_t kanjiMs = 0, kanjiAddy = 0;
                    for (wchar_t c : M) if (isK(c)) ++kanjiMs;
                    for (wchar_t c : A) if (isK(c)) ++kanjiAddy;
                    const bool known = cM < StatLattice::kInf && cA < StatLattice::kInf;
                    useAddy = AddyTrust::ScoreMs(why, use, known, cM - cA, mM < 0, mA < 0, kanjiMs, kanjiAddy, b - a) * 1000.0 > Tune(L"triShift", 0);
                } else if (why == 'n' || why == 's') {
                    if (mM < 0) useAddy = (statTuning.triUnreachable & (why == 'n' ? 1 : 4)) != 0;
                    else useAddy = (useVote ? mM - mA : mM) >= (why == 'n' ? statTuning.triMarginAgree : statTuning.triMarginStat);
                } else if (why == 'o' && mA >= 0) {
                    if (mM < 0) useAddy = (statTuning.triUnreachable & 2) != 0;
                    else useAddy = statTuning.triMarginOwn < (1 << 29) && mM - mA >= statTuning.triMarginOwn;
                } else if (why == 'm' && useVote && mM >= 0) {
                    // v1.2.10: the model alone differs from both. Without the usage table MS-IME was always right to stay;
                    // with it, a clear difference is the better judge (triMarginModel).
                    useAddy = mM - mA >= Tune(L"triMarginModel", 1000);
                }
                if (!(fit & 1) && !useAddy && statTuning.triTrustContext && why != 'm' && addyCtx && mA >= 0) useAddy = true;
                // The contextual-homophone table agrees with MS-IME about a clause in this region (音楽を|聴く).
                if (useAddy && statTuning.lockContextClauses && (!(fit & 1) || (fit & 2))) {
                    std::wstring ctxSurf;
                    for (size_t k = ciStart; k < ci && useAddy; ++k) {
                        if (k == 0 || msSurf[k].empty() || msSurf[k - 1].empty()) continue;
                        ctxSurf.clear();
                        if (LookupContextualHomophone(msSurf[k - 1], msClauses[k], ctxSurf) && ctxSurf == msSurf[k]) useAddy = false;
                    }
                }
                if (useAddy && statTuning.triKeepParticle && (!(fit & 1) || (fit & 4))) {
                    size_t pos = a;
                    for (size_t k = ciStart; k + 1 < ci && useAddy; ++k) {
                        pos += msClauses[k].size();
                        if (pos < a + 2 || pos >= b || msSurf[k].empty()) continue;
                        const wchar_t last = reading[pos - 1];
                        const bool topic = last == L'は' && msSurf[k].back() == L'は';
                        const bool tara = last == L'ら' && msSurf[k].back() == L'ら' && (reading[pos - 2] == L'た' || reading[pos - 2] == L'だ');
                        if ((topic || tara) && !adCut[pos] && adCut[pos - 1]) useAddy = false;
                    }
                }
                size_t kM = 0, kA = 0;
                bool dM = false, dA = false, hA = false;
                for (wchar_t c : M) { if (isK(c)) ++kM; if (isD(c)) dM = true; }
                for (wchar_t c : A) { if (isK(c)) ++kA; if (isD(c)) dA = true; if (isH(c)) hA = true; }
                if (useAddy && statTuning.keepBaseDigits && dM && !dA) useAddy = false;
                // MS-IME wrote Latin letters (SNS, PDF) where A spells the reading out (エスエヌエス): the model has no
                // Latin tokens, so such a rendering always counts as unreachable. Keep it.
                if (useAddy) {
                    auto isL = [](wchar_t c) {
                        return (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z') || (c >= 0xFF21 && c <= 0xFF3A) || (c >= 0xFF41 && c <= 0xFF5A);
                    };
                    bool lM = false, lA = false;
                    for (wchar_t c : M) if (isL(c)) { lM = true; break; }
                    for (wchar_t c : A) if (isL(c)) { lA = true; break; }
                    if (lM && !lA) useAddy = false;
                }
                if (useAddy && !(fit & 1) && mM >= 0 && mM < statTuning.triFilterBypass) {
                    // v1.2.6: when Addy's own lattice and the model agree ('n') and A brings a Kanji that M does not
                    // have, A is another word, not M with its Kanji written in Kana (都議に -> 研ぎに, 最多 -> 咲いた,
                    // 浅野 -> 朝の): the fewer-Kanji filter does not apply. DEV, MS-IME on: 12 fixed, 2 broken.
                    bool newKanji = false;
                    if (why == 'n' && Tune(L"tri126", 1) != 0)
                        for (wchar_t c : A) if (isK(c) && M.find(c) == std::wstring::npos) { newKanji = true; break; }
                    if ((statTuning.triFilters & 1) && kA < kM && !newKanji) useAddy = false;
                    if ((statTuning.triFilters & 2) && !hA && kA > 0 && !M.empty() && isH(M.back()) && kM > 0) useAddy = false;
                    if ((statTuning.triFilters & 4) && dA && !dM) useAddy = false;
                }
            }
            if (triLogOn && mKnown && aKnown && (M != A || why == 'r')) {
                TriRecord r;
                r.reading = reading.substr(a, b - a); r.ms = M; r.addy = A; r.stat = S;
                r.marginMs = mM; r.marginAddy = mA; r.usedAddy = useAddy; r.why = why; r.addyCtx = addyCtx;
                r.use = (int)std::lround(use); r.costDiff = costDiff;
                triLog.push_back(std::move(r));
            }
            if (useAddy) {
                changed = true;
                for (size_t k = aiStart; k < ai; ++k) { outClauses.push_back(adClauses[k]); outSurf.push_back(adSurf[k]); }
            } else {
                for (size_t k = ciStart; k < ci; ++k) { outClauses.push_back(msClauses[k]); outSurf.push_back(msSurf[k]); }
            }
            a = b;
        }
        if (changed) { msClauses.swap(outClauses); msSurf.swap(outSurf); }
    }

    // v1.2.4: SegmentIntoClausesCore() + the Kana numerals of NumberPhrase.h.
    std::vector<std::wstring> SegmentIntoClauses(const std::wstring& reading, bool useMsImeFallback, bool enableLearning = true) {
        _shortText135.clear();
        _contextWork134.Clear();
        _spanWork137.Clear();
        _glyphWork138.Clear();
        _numClauses.clear();
        AddyTrending::gEveryday1210 = CuratedOn(1);
        AddyNum::gNum127 = Tune(L"num127", 1) != 0;
        AddyNum::gNum128 = Tune(L"num128", 0x7fffffff);  // v1.2.8: bits of NumberPhrase.h gNum128 (0 = as v1.2.7)
        AddyNum::gNum129 = Tune(L"num129", 0x7fffffff);  // v1.2.9: bits of NumberPhrase.h gNum129 (0 = as v1.2.8)
        AddyNum::gNum1210 = Tune(L"num1210", 0x7fffffff);  // v1.2.10: bits of NumberPhrase.h gNum1210 (0 = as v1.2.9)
        std::vector<std::wstring> clauses = SegmentIntoClausesCore(reading, useMsImeFallback);
        if (_mappedStat.IsOpen() && Tune(L"numPhrase", 1) != 0) ApplyNumberPhrases(reading, clauses, useMsImeFallback);
        if (_mappedStat.IsOpen() && Tune(L"recut124", 1) != 0) ApplySentenceRecuts(reading, clauses);
        if (_mappedStat.IsOpen()) JoinClauses1210(clauses);
        KeepDigitHints1210(reading);
        if (_mappedStat.IsOpen() && Tune(L"name134", 1)) JoinHonorific134(reading, clauses, enableLearning);
        if (_mappedStat.IsOpen() && _phrases135.IsOpen()) PrepareShort135(reading, clauses, enableLearning);
        if (_mappedStat.IsOpen()) RepairBoundary137(reading, clauses, enableLearning);
        if (_mappedStat.IsOpen()) AlignChoices137(reading, clauses, enableLearning);
        return clauses;
    }

    // Treat the whole input as a short expression. Never let an unrelated
    // sentence or a previous IPC client supply the missing half of a phrase.
    AddyShortPhrase::Match ShortMatch135(const std::wstring& reading) const {
        auto match = _phrases135.Find(reading, Tune(L"short135", 31), Tune(L"pair135", 3), Tune(L"omit135", 6));
        if (match.text.empty() && Tune(L"tail136", 1)) {
            auto extra = _phrases135.FollowUp136(reading, Tune(L"short135", 31));
            if (!extra.text.empty()) {
                uint32_t total=0;
                std::wstring_view bare=reading;
                while (!bare.empty() && std::wstring_view(L"。！？、!?…").find(bare.back())!=bare.npos) bare.remove_suffix(1);
                if (!_mappedStat.Lookup(bare, total) || total==0) match=std::move(extra);
            }
        }
        if (match.text.empty() && _phrases135.IsOpen() && (Tune(L"short135", 31) & 4) && Tune(L"pair136", 1))
            match = AddyShortPair136::Find(reading, _mappedStat, Tune(L"pair138",6));
        if (!match.text.empty() && !match.Curated()) {
            // An observed pair may also be an established word, e.g. 上野公園.
            // Keep the lexical decoder in charge of registered compounds.
            uint32_t count = 0;
            const auto stem = std::wstring_view(reading).substr(0, match.consumed);
            if (_mappedStat.Lookup(stem, count) && count) return {};
            if (stem.size() != reading.size() && _mappedStat.Lookup(reading, count) && count) return {};
        }
        return match;
    }


    // A registered two-kanji compound should not lose to an unattested
    // spelling made by treating the first kanji as an independent noun.
    bool BreaksWord136(std::wstring_view r, std::wstring_view a, std::wstring_view b) const {
        if (a.size()!=b.size() || a.size()<2 || a[0]==b[0] || a.substr(1)!=b.substr(1)) return false;
        const auto han=[](auto c){return L'一'<=c && c<=L'鿿';};
        if (!han(a[0]) || !han(b[0]) || !han(a[1])) return false;
        size_t n=2;
        while (n<a.size() && han(a[n])) ++n;
        const auto tail=a.substr(n);
        if (r.size()<tail.size()+2 || r.substr(r.size()-tail.size())!=tail) return false;
        uint32_t total=0;
        const auto* p=_mappedStat.Lookup(r.substr(0,r.size()-tail.size()),total);
        bool found=false;
        for (uint32_t i=0;p && i<total;++i) {
            const auto s=_mappedStat.Surface(p[i]);
            if (s==b.substr(0,n)) return false;
            if (s==a.substr(0,n) && p[i].cost<4500) found=true;
        }
        return found;
    }

    // The same city may also be written as an ordinary noun or a company.
    // Only use an existing place-name entry with a competitive dictionary
    // cost and a second independent cue, such as a route or a destination.
    bool ReviewPlaces136(const std::wstring& r, std::vector<CandidateItem>& items, bool learn) const {
        using V=std::wstring_view;
        const int flags=Tune(L"places136",3);
        const size_t i=_clausePos134;
        if (!flags || items.size()<2 || !_shortText135.empty() || _clauseList.size()<2 ||
            i>=_clauseList.size() || _clauseList[i]!=r || r.size()<3 || r.size()>14 ||
            !_numClauses.empty() || !_digitHints.empty() || !UseLeft().empty() ||
            GetTickCount64()-_clauseHintsTick>=120000 || Personal134(r,learn)) return false;
        const auto personal=[](const CandidateItem& c) {
            return c.isAutoEnglish || c.isUserWord || c.isLearned || c.isAutoCorrected ||
                   c.annotation==L"学習" || c.annotation==L"略語" || c.annotation==L"日英混合";
        };
        if (personal(items[0])) return false;
        const auto suffix=[](V s,V t){return s.size()>=t.size()+2 && s.substr(s.size()-t.size())==t;};
        const auto primary=[&](V stem, bool unpaired=false)->V {
            if (stem.size()<2 || stem.size()>10) return {};
            uint32_t n=0;
            const auto* p=_mappedStat.Lookup(stem,n);
            int best=100000,place=100000;
            V text;
            for (uint32_t j=0;p && j<n;++j) {
                best=std::min(best,(int)p[j].cost);
                if (p[j].lid<1924 || p[j].lid>1928 || place<=p[j].cost) continue;
                const auto t=_mappedStat.Surface(p[j]);
                if (t.size()<2 || t==stem) continue;
                text=t;place=p[j].cost;
            }
            return place<=(unpaired ? 3500 : 3750) && place<=best+120 ? text : V{};
        };
        const auto part=[&](size_t pos)->V {
            return pos<_clauseList.size()?V(_clauseList[pos]):V{};
        };
        const V prev=i ? part(i-1) : V{}, next=part(i+1);
        const bool comparing=next.substr(0,2)==L"ほう";
        const V reading=r;
        V tail;
        bool linked=false;
        if (flags & 1) {
            for (V link : {L"より", L"から"}) {
                if (suffix(prev,link) && !primary(prev.substr(0,prev.size()-link.size())).empty()) {
                    for (V p : {L"まで",L"への",L"には",L"へ",L"に",L"の",L""}) {
                        if (!suffix(reading,p)) continue;
                        if (link==L"より" && !((p==L"の" && comparing) || p.empty())) continue;
                        if (!primary(reading.substr(0,reading.size()-p.size())).empty()) {
                            tail=p;linked=true;break;
                        }
                    }
                }
                if (linked) break;
                if (!suffix(reading,link)) continue;
                for (V p : {L"まで",L"への",L"には",L"へ",L"に",L"の",L""}) {
                    if (!suffix(next,p)) continue;
                    if (link==L"より" && !(p==L"の" && part(i+2).substr(0,2)==L"ほう")) continue;
                    if (!primary(next.substr(0,next.size()-p.size())).empty()) {
                        tail=link;linked=true;break;
                    }
                }
                if (linked) break;
            }
        }
        if (!linked && (flags & 2) && !next.empty()) {
            for (V p : {L"には",L"にも",L"へ",L"に"}) {
                if (!suffix(reading,p)) continue;
                const auto adverb=next==L"いつか" || next==L"すぐ" || next==L"こんど" || next==L"また" ||
                                  next==L"いちど" || next==L"しばらく" || next==L"こんかい";
                const size_t pos=i+1+size_t(adverb);
                const auto* a=pos<_clauseList.size() ? HintAt134(pos) : nullptr;
                const V hint=a ? V(*a) : V{};
                if (!hint.empty() && (hint.front()==L'行' || hint.front()==L'住' || hint.front()==L'泊' ||
                    hint.substr(0,2)==L"出張" || hint.substr(0,2)==L"旅行" || hint.substr(0,3)==L"引っ越")) {
                    tail=p;linked=true;
                }
                break;
            }
        }
        if (!linked) return false;
        const V place=primary(reading.substr(0,reading.size()-tail.size()),tail==L"に" || tail==L"へ" || tail==L"には" || tail==L"にも");
        if (place.empty() || PersonalPart135(r,learn)) return false;
        const auto wanted=std::wstring(place)+std::wstring(tail);
        if (wanted==items.front().text) return true;
        for (size_t k=1;k<items.size() && k<4;++k) {
            if (items[k].text!=wanted || personal(items[k])) continue;
            std::rotate(items.begin(),items.begin()+k,items.begin()+k+1);
            return true;
        }
        return false;
    }

    // v1.3.6. Some inflections of 行く also match 入る (いる). The latter
    // reading is productive in idioms, but not the normal reading of 入る
    // after a destination. Do not use a topic match to change the verb.
    static bool EnterIdiom136(std::wstring_view left) {
        for (std::wstring_view v : {L"気に", L"手に", L"堂に", L"目に", L"耳に", L"念に",
                                    L"身に", L"心に", L"夢に", L"仲間に", L"恐れ", L"感", L"痛み"})
            if (left.size() >= v.size() && left.substr(left.size()-v.size()) == v) return true;
        return false;
    }

    // Reduced context alone is a poor reason to replace a very frequent
    // spelling. A second, independent cue must come from a different word.
    double CueReview136(const std::wstring& text, const std::wstring& alt, float evidence,
                        bool both, size_t rank) const {
        const int flags = Tune(L"cues136", 3);
        if (!(flags & 6) || !_cues136.IsOpen() || evidence < -1.5f) return 0.;
        AddySpellingCues::Match q;
        if (!_cues136.Compare(text, alt, q) || q.adjacent ||
            q.left.size()+q.right.size() < 5 || q.first.size()!=q.second.size()) return 0.;
        if ((Tune(L"guard136",7)&2) && q.Content()<2) return 0.;
        const bool compound = q.Compound();
        if (!(flags & (compound ? 2 : 4))) return 0.;
        if (!both && (!compound || evidence || q.Margin()<3.)) return 0.;
        if (q.left.find(q.second)!=q.left.npos || q.right.find(q.second)!=q.right.npos) return 0.;
        if (both && evidence<0.f && q.frequency>q.alternative) return 0.;
        const double signal = q.Margin();
        if (signal < (compound ? .65 : 2.0)) return 0.;
        if (!compound && (evidence < .25f || rank>2)) return 0.;
        if (q.left.empty() && (AddyContextModel::Sentence::CalendarStart(q.first) ||
                               AddyContextModel::Sentence::CalendarStart(q.second))) return 0.;
        const double delta = _mappedUse.Cost(text, false, false) - _mappedUse.Cost(alt, false, false);
        if (delta < (compound ? -4. : -3.)) return 0.;
        const double score = signal + .55*evidence + .30*std::min(2.,delta);
        double cutoff = .01 * (compound ? Tune(L"cueWord136", 500) : Tune(L"cueVerb136", 715));
        if (!both) cutoff += 1.5;
        if (rank>2) cutoff += 1.;
        if (q.frequency>1000 && q.alternative<10 && evidence<4.f) cutoff += 1.25;
        return score>=cutoff ? score : 0.;
    }

    // After normal ranking, a word can still be missing from the winning
    // lattice path. Reconsider only existing close candidates. Require
    // agreement between the masked context model and the character model.
    void ReviewChoice135(const std::wstring& r, const std::wstring& previous,
                         std::vector<CandidateItem>& items, bool learn) const {
        const int flags = Tune(L"review135", 3);
        if (!flags || items.size() < 2 || !_context134.IsOpen() || !_mappedUse.IsOpen() ||
            !_shortText135.empty() || _clausePos134 >= _clauseList.size() || _clauseList.size() < 2 ||
            _numClauses.count(r) || !UseLeft().empty() || r.size() < 2 || r.size() > 17 ||
            Personal134(r, learn) || GetTickCount64() - _clauseHintsTick >= 120000) return;
        const auto special = [](const CandidateItem& c) {
            return c.isUserWord || c.isAutoEnglish || c.isAutoCorrected || c.isLearned ||
                   c.annotation == L"流行・ネット" || c.annotation == L"ネット・動画" ||
                   c.annotation == L"日英混合" || c.annotation == L"学習" || c.annotation == L"略語";
        };
        const auto& a = items[0].text;
        if (special(items[0]) || ContainsAnyDigit(a) || a.size() < 2 || a.size() > 12) return;
        // A time expression at the beginning, or a name with an honorific,
        // is especially vulnerable to a coincidental match later in the text.
        if (!_clausePos134 && AddyContextModel::Sentence::CalendarStart(a)) return;
        for (auto title : {L"さん", L"ちゃん", L"くん", L"様", L"君"})
            if (a.find(title) != std::wstring::npos) return;
        std::wstring l, h;
        Around1210(r, previous, l, h);
        if (l.size()+h.size() < 5 || l.size()+h.size()+a.size() > 96) return;
        const auto text = l+a+h;
        AddyContextModel::Sentence context(_context134, text, _contextWork134);
        double best = 0.;
        size_t at = 0;
        for (size_t i = 1; i < items.size() && i < 3; ++i) {
            const auto& b = items[i].text;
            if (special(items[i]) || ContainsAnyDigit(b) || !HasKanjiChar(b)) continue;
            const auto alt = l+b+h;
            bool both = false;
            AddyContextModel::Sentence::Match m;
            const float e = context.Difference(alt, 1, &both, .14f, 3, &m);
            if (m.ending || m.linked || (Tune(L"keepWord136", 1) && BreaksWord136(r,a,b))) continue;
            if (Tune(L"travel136", 1) && a.rfind(L"行っ",0)==0 && b.rfind(L"入っ",0)==0 &&
                r.rfind(L"いっ",0)==0 && !EnterIdiom136(l)) continue;
            const double cue = CueReview136(text, alt, e, both, i+1);
            if (cue > best) {best=cue;at=i;}
            if (m.context < 5 || e < .01 * Tune(L"reviewKanji135", 345)) continue;
            if (both) {
                if (!(flags & 1) || (!m.twoKanji && a.size() != b.size())) continue;
            } else {
                // Literal kana is often deliberate. Restrict the exception to
                // an unconverted noun with an explicit following particle.
                if (!(flags & 2) || a != r || a.size() < 3 || b.size() < 2 ||
                    std::wstring_view(L"のをがとはにもで").find(a.back()) == std::wstring_view::npos ||
                    a.back() != b.back() || e < .01 * Tune(L"reviewKana135", 625)) continue;
            }
            const double margin = _mappedUse.Cost(text, false, false) - _mappedUse.Cost(alt, false, false);
            if (margin <= .15 || (both && e + std::min(2., margin) < 5.)) continue;
            if (both && ContextFor1210(l, b, a, h) <= 0.) continue;
            const double score = e + std::min(3., margin);
            if (score > best) { best = score; at = i; }
        }
        if (at && !PersonalPart135(r, learn)) std::rotate(items.begin(), items.begin()+at, items.begin()+at+1);
    }

    void AlignChoices137(const std::wstring& reading, std::vector<std::wstring>& clauses, bool learn) {
        namespace E=AddyEndings137;
        const size_t mark=reading.find(L"はか");
        if (mark==reading.npos || reading.find(L"はか",mark+2)==reading.npos ||
            clauses!=_clauseList || _clauseHints.size()!=clauses.size() || !UseLeft().empty() ||
            !_numClauses.empty() || !_digitHints.empty() || !_shortText135.empty() ||
            Personal134(reading,learn) || !Tune(L"endings137",1)) return;
        using V=std::wstring_view;
        for (size_t i=0;i<clauses.size();++i) {
            std::wstring phrase;
            for (size_t j=i;j<clauses.size() && phrase.size()<26;++j) {
                if (_clauseHints[j].first!=clauses[j] || Personal134(clauses[j],learn)) break;
                phrase+=clauses[j];
                const V s=phrase;
                const size_t first=s.find(L"はか");
                if (first==s.npos) continue;
                const size_t second=s.find(L"はか",first+2);
                if (second==s.npos) continue;
                const auto end=s.substr(second+2);
                if (!end.empty() && end!=L"で" && end!=L"に" && end!=L"を" && end!=L"が" && end!=L"は") break;
                const V left=s.substr(0,first+2),right=s.substr(first+2,second-first);
                const auto* a=E::Vote(left);
                const auto* b=E::Vote(right);
                if (!a || !b || a==b || a->kind!=b->kind || Personal134(phrase,learn) ||
                    PersonalPart135(phrase,learn)) break;
                const std::wstring r1(left),r2(s.substr(first+2));
                const auto t1=std::wstring(a->word)+L"派か";
                const auto t2=std::wstring(b->word)+L"派か"+std::wstring(end);
                clauses.erase(clauses.begin()+i,clauses.begin()+j+1);
                clauses.insert(clauses.begin()+i,{r1,r2});
                _clauseHints.erase(_clauseHints.begin()+i,_clauseHints.begin()+j+1);
                _clauseHints.emplace(_clauseHints.begin()+i,r1,t1);
                _clauseHints.emplace(_clauseHints.begin()+i+1,r2,t2);
                _clauseList=clauses;
                _clauseHintsTick=GetTickCount64();
                _rankSentence.reset();
                return;
            }
        }
    }

    void ReviewEndings137(const std::wstring& r,const std::wstring& previous,
                          std::vector<CandidateItem>& items,bool learn) const {
        namespace E=AddyEndings137;
        if (items.empty() || r.empty() || r.size()>28 || !E::Relevant(r) || !Tune(L"endings137",1) ||
            !_shortText135.empty() || !UseLeft().empty() || _clausePos134>=_clauseList.size() ||
            _clauseList[_clausePos134]!=r || GetTickCount64()-_clauseHintsTick>=120000 ||
            (_numClauses.count(r) && r.rfind(L"いっぱい",0)!=0) || Personal134(r,learn)) return;
        const auto& first=items[0];
        if (first.isUserWord || first.isLearned || first.isAutoEnglish || first.isAutoCorrected ||
            first.annotation==L"略語" || first.annotation==L"日英混合") return;
        std::wstring l,h;
        Around1210(r,previous,l,h);
        std::wstring word=E::Better(r,first.text,l,h);
        if (word.empty()) {
            const auto* hint=HintAt134(_clausePos134);
            if (hint && hint->find(L"派か")!=std::wstring::npos &&
                (l.find(L"派か")!=l.npos || h.find(L"派か")!=h.npos)) word=*hint;
        }
        if (word.empty() || word==first.text || PersonalPart135(r,learn)) return;
        auto pos=std::find_if(items.begin(),items.end(),[&](const auto& c){return c.text==word;});
        if (pos!=items.end()) {
            if (!pos->isUserWord && !pos->isAutoEnglish && !pos->isAutoCorrected && !pos->isLearned)
                std::rotate(items.begin(),pos,pos+1);
        } else if (word==r || !WordsOf1210(r,word).empty()) {
            items.insert(items.begin(),CandidateItem{std::move(word),L"文脈"});
        }
    }

    // Lazily build one lattice for every comparison in this clause.
    AddyMorph138::Pair Morphology138(const std::wstring& reading, const std::wstring& a,
                                    const std::wstring& b, size_t prefix, size_t suffix,
                                    std::unique_ptr<AddyMorph138::Clause>& cache) const {
        namespace M = AddyMorph138;
        if (!cache) {
            cache=std::make_unique<M::Clause>();
            cache->ready=BuildStat(reading,cache->lattice,false);
            if (cache->ready) cache->first=M::Words(cache->lattice,reading.size(),a);
        }
        if (!cache->ready) return {};
        return M::Compare(M::Describe(_mappedStat,reading,a,prefix,suffix,cache->first),
                          M::Describe(_mappedStat,reading,b,prefix,suffix,
                                      M::Words(cache->lattice,reading.size(),b)));
    }
    void ReviewSpan137(const std::wstring& reading, const std::wstring& previous,
                       std::vector<CandidateItem>& items, bool learning, bool place=false) {
        namespace S = AddySpan137;
        namespace R = AddyRank138;
#ifndef ADDY_PROBE_137
        if (!_span137.IsOpen() || !_examples137.IsOpen() || !_cues136.IsOpen() ||
            !Tune(L"span137",1)) return;
        const bool rerank=R::Available(_semantic138,_glyph138) && Tune(L"rank138",1);
        // A verified pair of place names or an explicit destination takes
        // priority over a homophone suggested by the wider topic.
        if (rerank && place && Tune(L"route138",1)) return;
#else
        constexpr bool rerank=false;
#endif
        if (items.size()<2 || !_mappedUse.IsOpen() || !_context134.IsOpen() ||
            _clausePos134>=_clauseList.size() || !_shortText135.empty() ||
            reading.size()<2 || reading.size()>20 || _numClauses.count(reading) ||
            GetTickCount64()-_clauseHintsTick>=120000 || Personal134(reading,learning)) return;
        // When readings were supplied, require them to reconstruct the
        // committed text. The surface-only protocol has its own model.
        // Never fall back to it when annotated pieces failed to match.
        const bool continued=!UseLeft().empty();
        const bool surface=continued && leftSurfaceOnly138;
        if (continued && (!rerank || !Tune(L"continue138",1) ||
            (surface ? (!R::WithSurface || !Tune(L"surface138",1)) : !LeftWords()))) return;
        const auto ordinary = [](const CandidateItem& c) {
            return !(c.isUserWord || c.isLearned || c.isAutoEnglish || c.isAutoCorrected) &&
                   c.text.size()<=15 && S::Plain(c.text) && c.annotation!=L"流行・ネット" &&
                   c.annotation!=L"ネット・動画" && c.annotation!=L"日英混合" &&
                   c.annotation!=L"学習" && c.annotation!=L"略語";
        };
        if (!ordinary(items.front())) return;
        const auto& a=items.front().text;
        for (auto title : {L"さん", L"ちゃん", L"くん", L"様", L"君"})
            if (a.find(title)!=std::wstring::npos) return;
        std::wstring l,r;
        Around1210(reading,previous,l,r);
        if (l.size()+r.size()+a.size()>96) return;
        const auto* hint=HintAt134(_clausePos134);
        const auto text=l+a+r;
        // The previous phrase can already identify the verb unambiguously.
        // Do not replace it with a more frequent spelling at a commit boundary.
        std::wstring anchored;
        if (continued && LookupContextualHomophone(l,reading,anchored) && anchored==a) return;
        S::Sentence first(_context134,text,_contextWork134), span(_span137,text,_spanWork137);
#ifndef ADDY_PROBE_137
        if (text.size()<(rerank?5u:6u) || (!continued && _clauseList.size()<2)) return;
        S::Sentence glyph(_glyph138,text,_glyphWork138);
#endif
        const auto* paths=SpellingsOf1210(reading);
        if (!paths) return;
        const auto cost=[&](const std::wstring& s) {
            for (const auto& p:paths->all) if (p.text==s) return p.cost-paths->best;
            return 15000;
        };
        const int ca=cost(a);
        size_t winner=0;
        float best=0.f;
        size_t alternate=0;
        float runner=.01f*Tune(L"runner138",-210);
        std::unique_ptr<AddyMorph138::Clause> morphologyCache;
        for (size_t i=1; i<items.size() && i<5; ++i) {
            if (!ordinary(items[i])) continue;
            const auto& b=items[i].text;
            const int cb=cost(b);
            // Unconstrained predictions and dictionary completions may use
            // a different reading. They are ineligible to become first.
            if (cb==15000 && b!=reading) continue;
            S::Features f={};
            if (!S::Shape(a,b,l.size(),r.size(),f)) continue;
            const auto alt=l+b+r;
            if (alt.size()>96) continue;
            S::Boundaries(text,alt,f);
            f[S::Rank]=float(i+1);
            f[S::HintA]=hint && *hint==a; f[S::HintB]=hint && *hint==b;
            f[S::SizeA]=float(a.size()); f[S::SizeB]=float(b.size()); f[S::Reading]=float(reading.size());
            f[S::LiteralA]=a==reading; f[S::LiteralB]=b==reading;
            f[S::ClauseCostA]=float(ca); f[S::ClauseCostB]=float(cb);
            f[S::PathGap]=float(ca-cb);
            f[S::OriginalPath]=ca!=15000; f[S::AltPath]=cb!=15000;
            f[S::BreakWord]=BreaksWord136(reading,a,b);
            const auto gap=[&](const std::wstring& x, const std::wstring& y, bool edges=false) {
                return float(_mappedUse.Cost(x,edges,edges)-_mappedUse.Cost(y,edges,edges));
            };
            f[S::TextGap]=gap(text,alt);
#ifndef ADDY_PROBE_137
            // Only challenge close alternatives. Keep deliberate kana and
            // counter/name boundaries intact. Most unrelated suggestions
            // can be rejected before computing the new contextual features.
            if (f[S::Calendar] || f[S::BreakWord] || !f[S::HanB]) continue;
            // Earlier passes can deliberately choose two different spellings
            // for equal readings. An exact repetition elsewhere in the text
            // is not evidence strong enough to undo that contextual choice.
            if (rerank && b.size()>=2 && f[S::HanA] &&
                (items.front().annotation==L"文脈" || (hint && *hint!=a)) &&
                (l.find(b)!=std::wstring::npos || r.find(b)!=std::wstring::npos)) continue;
            const bool previousShape=text.size()>=6 && f[S::Context]>=5 &&
                !(f[S::TextGap]<-6.f && f[S::PathGap]<0) && !(i>2 && f[S::TextGap]<-2.f);
            const bool close=rerank && f[S::Context]>=4 &&
                (f[S::TextGap]>=-12.f || f[S::PathGap]>0);
            if (!previousShape && !close) continue;
            if (a.rfind(L"行っ",0)==0 && b.rfind(L"入っ",0)==0 &&
                reading.rfind(L"いっ",0)==0 && !EnterIdiom136(l)) continue;
#endif
            f[S::AloneGap]=gap(a,b);
            f[S::ContextGap]=f[S::TextGap]-f[S::AloneGap];
            f[S::LocalGap]=gap(l+a,l+b)-f[S::AloneGap];
            f[S::EndingGap]=gap(a+r,b+r)-f[S::AloneGap];
            f[S::TotalGap]=gap(text,alt,true);
            double own=0., odds=0.;
            f[S::ContextOdds]=float(ContextFor1210(l,b,a,r,&own));
            f[S::OwnOdds]=float(own);
            f[S::RankValid]=RankOdds1211(reading,previous,b,a,odds);
            f[S::RankOdds]=float(odds);
#ifndef ADDY_PROBE_137
            if (!(previousShape && odds>=-4.5) && !(close && odds>=-7.5)) continue;
#endif
            bool both=false;
            S::Sentence::Match m;
            f[S::Context134]=first.Difference(alt,1,&both,0.f,0,&m);
            f[S::Prior134]=m.logPrior; f[S::Support134]=float(m.support); f[S::Peak134]=float(m.peak);
            f[S::Two134]=m.twoKanji; f[S::Edge134]=m.ending; f[S::Linked134]=m.linked; f[S::Both134]=both;
            // The training corpus often uses the generic 聞く even for music.
            // Preserve deliberate 聴く when both independent context estimates
            // support it. Other senses such as 効く remain eligible.
            if (continued && a.front()==L'聴' && b.front()==L'聞' &&
                f[S::Context134]<-2.f && f[S::ContextOdds]<-750.f) continue;
            AddySpellingCues::Match cues;
            if (_cues136.Compare(text,alt,cues)) {
                f[S::CueWords]=float(cues.pairs); f[S::CueGlyphs]=float(cues.singles);
                f[S::CueTogether]=float(cues.Margin()); f[S::CueAdjacent]=cues.adjacent;
                f[S::CueCountA]=float(cues.frequency); f[S::CueCountB]=float(cues.alternative);
                f[S::CueContext]=float(cues.Content());
            }
#ifdef ADDY_PROBE_137
            S::records.push_back({text,alt,a,b,f});
#else
            S::Neural(span,alt,f);
            const auto e=_examples137.Compare(text,alt,(size_t)f[S::Prefix],(size_t)f[S::Suffix]);
            std::copy(e.begin(),e.end(),f.begin()+S::ExampleSupportA);
            float score;
            if (rerank) {
                S::Sentence other(_glyph138,alt,_glyphWork138);
                int minimum=surface ? Tune(L"surfaceGate138",65) :
                    continued ? Tune(L"leftGate138",46) :
                    f[S::HanA] ? Tune(L"gate138",28) : Tune(L"gateKana138",48);
                if (!continued) {
                    if (f[S::Context]<9) minimum=std::max(minimum,Tune(L"briefGate138",115));
                    const int protection=R::Protection(f);
                    if (protection && Tune(L"protect138",1) && S::Odds(f)<0.f) minimum+=protection;
                }
                const unsigned context=surface?2u:continued?1u:0u;
                AddyMorph138::Pair morphology{};
                if (R::Morph & (1u << context))
                    morphology=Morphology138(reading,a,b,size_t(f[S::InnerL]),size_t(f[S::InnerR]),morphologyCache);
                const float odds138=R::Odds(f,_semantic138,glyph,other,context,morphology);
                score=odds138-.01f*minimum;
                // Check only proposals that could actually replace the head.
                // During an ordinary conversion the trees do not otherwise
                // need to reconstruct separate word paths for each candidate.
                if (score>best && f[S::Common] && f[S::WidthA]==1.f && f[S::InnerL]>=2.f &&
                    f[S::PathGap]<-1200.f && Tune(L"compound138",1)) {
                    if (!(R::Morph & (1u << context)))
                        morphology=Morphology138(reading,a,b,size_t(f[S::InnerL]),size_t(f[S::InnerR]),morphologyCache);
                    if (AddyMorph138::DetachesNoun(morphology)) continue;
                }
                if (odds138>runner) {runner=odds138;alternate=i;}
            } else {
                const auto minimum=f[S::HanA] ? Tune(L"gate137",32) : Tune(L"gateKana137",40);
                score=S::Odds(f)-.01f*minimum;
            }
            if (score>best) { best=score; winner=i; }
#endif
        }
        if ((!winner && alternate<=1) || PersonalPart135(reading,learning)) return;
        if (winner) {
            std::rotate(items.begin(),items.begin()+winner,items.begin()+winner+1);
        } else if (Tune(L"second138",1)) {
            // Keep the user's preferred spelling and an explicitly offered
            // kana variant in place. Move only an ordinary existing candidate.
            size_t slot=1;
            if (items[1].annotation==L"表記" || items[1].text==reading ||
                InKana132(reading,items.front().text)==items[1].text) ++slot;
            for (size_t k=1;k<alternate;++k) if (!ordinary(items[k])) return;
            if (slot<alternate)
                std::rotate(items.begin()+slot,items.begin()+alternate,items.begin()+alternate+1);
        }
    }

    bool PersonalPart135(const std::wstring& r, bool learn) const {
        if (_userDict.empty() && (!learn || _learningDict.empty()) && _candPrefs.empty()) return false;
        for (size_t i = 0; i + 2 <= r.size(); ++i)
            for (size_t n = 2; i + n <= r.size(); ++n) {
                const auto key = r.substr(i, n);
                if (_userDict.count(key) || (learn && _learningDict.count(key)) ||
                    (n != r.size() && _candPrefs.count(key))) return true;
            }
        return false;
    }

    void PrepareShort135(const std::wstring& r, std::vector<std::wstring>& clauses, bool learn) {
        if (clauses.empty() || !UseLeft().empty() || r.size() < 2 || r.size() > 36 ||
            !_numClauses.empty() || !_digitHints.empty()) return;
        const auto match = ShortMatch135(r);
        if (match.text.empty()) return;
        ReloadUserDictIfChanged();
        if (learn) ReloadLearningIfChanged();
        ReloadCandPrefsIfChanged();
        // Whole-expression preferences apply to a single candidate list.
        // Do not bypass a hide or pin by assembling that phrase from parts.
        // An explicit choice made on a joined phrase is also stored under
        // the whole reading. Preserve that boundary when learning is enabled.
        // Automatic commits and personal entries on individual parts do not
        // give this phrase permission to override those parts.
        const auto chosenWhole = [&]() {
            if (!learn || _learningStats.empty() || !Learn1210(4)) return false;
            const auto it = _learningStats.find(r);
            return it != _learningStats.end() &&
                std::any_of(it->second.begin(), it->second.end(),
                            [](const auto& s) { return !s.second.instead.empty(); });
        };
        if (clauses.size() > 1 && (_candPrefs.count(r) || chosenWhole())) {
            if (std::any_of(clauses.begin(), clauses.end(),
                    [&](const auto& c) { return Personal134(c, learn); })) return;
            clauses = {r};
            _clauseList = clauses;
            _clauseHints = {{r, match.text}};
            _clauseHintsTick = GetTickCount64();
        }
        if (PersonalPart135(r, learn)) return;
        std::wstring check;
        for (const auto& c : clauses) {
            if (c.empty() || (c.size() == 1 && Personal134(c, learn))) return;
            check += c;
        }
        if (check != r) return;
        std::vector<std::wstring> pieces;
        bool aligned = AddyShortPhrase::Split(clauses, match.text, _clauseHints, pieces);
        // A run of Kanji has no literal boundary. Confirm that each changed
        // piece really is a spelling of its own reading before exposing it to
        // manual selection, pinning or learning (は|しとった is not 箸|取った).
        if (aligned && pieces.size() > 1) {
            for (size_t i = 0; i < pieces.size(); ++i) {
                if (pieces[i] == clauses[i] || (i < _clauseHints.size() &&
                    _clauseHints[i].first == clauses[i] && _clauseHints[i].second == pieces[i])) continue;
                if (WordsOf1210(clauses[i], pieces[i]).empty()) { aligned = false; break; }
            }
        }
        if (!aligned) {
            // A genuinely different boundary, e.g. 仕事は|いった vs 仕事入った.
            // Only explicitly listed expressions can replace such a split.
            if (!match.Curated() || !Tune(L"join135", 1)) return;
            clauses = {r};
            pieces = {match.text};
        }
        if (_clauseList != clauses || _clauseHints.empty()) {
            _clauseHints.clear();
            for (size_t i = 0; i < clauses.size(); ++i)
                _clauseHints.emplace_back(clauses[i], pieces[i]);
            _clauseList = clauses;
        }
        _clauseHintsTick = GetTickCount64();
        _shortText135 = std::move(pieces);
    }

    // Keep the former first candidate reachable, and leave pin/hide to the
    // normal final pass. Manual selections in a preceding clause take priority.
    void OfferShort135(const std::wstring& r, const std::wstring& previous,
                       std::vector<CandidateItem>& items, bool learn) const {
        if (items.empty() || items[0].isUserWord || items[0].isAutoEnglish ||
            (items[0].isLearned && items[0].annotation != L"事前学習") || _userDict.count(r) ||
            (learn && _learningDict.count(r)) || !_phrases135.IsOpen() || !UseLeft().empty()) return;
        std::wstring word;
        if (!_shortText135.empty() && _shortText135.size() == _clauseList.size() &&
            _clausePos134 < _shortText135.size() && GetTickCount64() - _clauseHintsTick < 120000) {
            if (_clausePos134 && !previous.empty() && previous != _shortText135[_clausePos134 - 1]) return;
            word = _shortText135[_clausePos134];
        } else if (previous.empty() && (_clauseList.empty() ||
                   (_clauseList.size() == 1 && _clauseList[0] == r))) {
            word = ShortMatch135(r).text;
            if (word.empty() || PersonalPart135(r, learn)) return;
        }
        if (word.empty() || word == items[0].text) return;
        auto it = std::find_if(items.begin(), items.end(), [&](const auto& c) { return c.text == word; });
        if (it == items.end()) items.insert(items.begin(), CandidateItem{std::move(word), L"短文"});
        else std::rotate(items.begin(), it, it + 1);
    }

    // A short name can be split into a verb and さん or even けい|ごちゃん.
    // Only join complete clauses. Never absorb an explicitly registered word.
    void JoinHonorific134(const std::wstring& reading, std::vector<std::wstring>& clauses, bool learning) {
        if (clauses.empty() || reading.size() < 4 || clauses[0].size() > 18) return;
        const auto beginning = std::wstring_view(reading).substr(0, 18);
        if (beginning.find(L"さん") == std::wstring_view::npos && beginning.find(L"くん") == std::wstring_view::npos &&
            beginning.find(L"ちゃん") == std::wstring_view::npos && beginning.find(L"さま") == std::wstring_view::npos) return;
        // The very first segmentation can precede Convert() after startup.
        // Load saved pins and exclusions before deciding on a new boundary.
        ReloadCandPrefsIfChanged();
        if (Tune(L"family134", 1) && SplitFullName134(clauses, learning)) return;
        if (clauses.size() < 2 || clauses[0].size() > 7) return;
        std::wstring head;
        for (size_t i = 0; i < clauses.size() && i < 4; ++i) {
            const auto& part = clauses[i];
            if (Personal134(part, learning)) return;
            head += part;
            if (head.size() > 13) return;
            if (!i) continue;
            AddyHonorific::Match m;
            const bool chosen = Personal134(head, learning);
            if (!AddyHonorific::Find(_mappedStat, head, m, false, chosen) || m.word || (!m.listed && !chosen)) continue;
            if (i + 1 < clauses.size() && (m.suffix == L"さん" || m.suffix == L"くん" || m.suffix == L"ちゃん" || m.suffix == L"さま")) continue;
            // A preference on the combined reading must be applied to that
            // reading. Only entries on one of the parts prevent joining.
            if (_userDict.count(head) || Personal134(std::wstring(m.head), learning)) return;
            std::wstring prior;
            auto hint = _clauseHints.begin();
            for (size_t k = 0; k <= i; ++k) {
                if (hint != _clauseHints.end() && hint->first == clauses[k]) {
                    prior += hint->second;
                    hint = _clauseHints.erase(hint);
                } else prior += clauses[k];
            }
            if (!HasKanjiChar(prior) || !AddyHonorific::IsName(_mappedStat, m, prior))
                prior = std::wstring(m.preferred) + m.Tail();
            _clauseHints.insert(_clauseHints.begin(), {head, std::move(prior)});
            clauses.erase(clauses.begin(), clauses.begin() + (std::ptrdiff_t)i);
            clauses[0] = head;
            _clauseList = clauses;
            return;
        }
    }

    bool Personal134(const std::wstring& key, bool learning) const {
        return _userDict.count(key) || (learning && _learningDict.count(key)) || _candPrefs.count(key);
    }

    // Give the surname and the first name separate candidate lists. Limit
    // this recut to a strong match at the start and never break a listed
    // full name or an expression the user has registered or learned.
    bool SplitFullName134(std::vector<std::wstring>& clauses, bool learning) {
        if (_clauseList != clauses || _clauseHints.size() != clauses.size()) return false;
        std::wstring head, prior;
        for (size_t i = 0; i < clauses.size() && i < 5; ++i) {
            if (Personal134(clauses[i], learning) || clauses[i] != _clauseHints[i].first) return false;
            head += clauses[i];
            prior += _clauseHints[i].second;
            if (head.size() > 18) return false;
            if (head.size() < 6) continue;
            for (size_t n = std::min<size_t>(head.size() - 4, 6); n >= 2; --n) {
                const auto first = std::wstring_view(head).substr(n);
                AddyHonorific::Match m;
                if (!AddyHonorific::Find(_mappedStat, first, m, true) || !m.listed) continue;
                const auto family = AddyHonorific::Family(_mappedStat, std::wstring_view(head).substr(0, n));
                if (family.empty()) continue;
                const bool familyHint = prior.compare(0, family.size(), family) == 0;
                if (m.word && !familyHint) continue;
                const std::wstring surname = head.substr(0, n), given(first), plain(m.head);
                const auto full = surname + plain;
                if (AddyHonorific::Established(_mappedStat, full, m.suffix) ||
                    Personal134(head, learning) || Personal134(surname, learning) || Personal134(given, learning) ||
                    Personal134(plain, learning) || Personal134(full, learning) || (i == 1 && clauses.front() == surname)) return true;
                if (prior.size() > m.Tail().size() && Sure131(full, std::wstring_view(prior).substr(0, prior.size()-m.Tail().size()))) return true;
                if (familyHint && AddyHonorific::IsName(_mappedStat, m, std::wstring_view(prior).substr(family.size()))) return true;
                clauses.erase(clauses.begin(), clauses.begin() + (std::ptrdiff_t)i + 1);
                clauses.insert(clauses.begin(), {surname, given});
                _clauseHints.erase(_clauseHints.begin(), _clauseHints.begin() + (std::ptrdiff_t)i + 1);
                _clauseHints.insert(_clauseHints.begin(), {{surname, std::wstring(family)}, {given, std::wstring(m.preferred) + m.Tail()}});
                _clauseList = clauses;
                return true;
            }
        }
        return false;
    }

    // Keep the Japanese reading in the list. Do not change the spelling of
    // a longer compound or a word the user chose, registered or learned.
    void OfferInitialism134(const std::wstring& reading, std::vector<CandidateItem>& result, bool learning) const {
        if (result.empty() || result[0].isAutoEnglish || !Tune(L"letterList134", 1)) return;
        const auto* term = AddyVocab::Initialism134(reading);
        if (!term) return;
        const auto tail = std::wstring_view(reading).substr(std::wcslen(term->reading));
        if (!tail.empty() && tail != L"について" && tail != L"についての" && tail != L"、" && tail != L"。" &&
            std::none_of(std::begin(kTail133), std::end(kTail133), [&](const auto t) { return tail == t; })) return;
        // Always offer the spelling so it can still be pinned. Preserve
        // personal entries ahead of it and let step 8 apply any pins/hides.
        const bool keep = result[0].isUserWord || (result[0].isLearned && result[0].annotation != L"事前学習") ||
                          _userDict.count(reading) || (learning && _learningDict.count(reading)) ||
                          (!tail.empty() && Personal134(term->reading, learning));
        std::wstring text(term->surface);
        text += tail;
        auto it = std::find_if(result.begin(), result.end(), [&](const auto& c) { return c.text == text; });
        auto to = result.begin() + (keep ? 1 : 0);
        if (it == result.end()) result.insert(to, CandidateItem{ std::move(text), L"略語" });
        else if (it > to) std::rotate(to, it, it + 1);
    }

    void OfferName134(const std::wstring& reading, std::vector<CandidateItem>& result, bool learning) const {
        if (result.empty() || result[0].isUserWord || result[0].isAutoEnglish ||
            (result[0].isLearned && result[0].annotation != L"事前学習") || !Tune(L"name134", 1)) return;
        AddyHonorific::Match m;
        const bool afterFamily = _clausePos134 == 1 && _clauseList.size() >= 2 && Tune(L"family134", 1) &&
            !AddyHonorific::Family(_mappedStat, _clauseList[0]).empty();
        if (!AddyHonorific::Find(_mappedStat, reading, m, afterFamily) || Personal134(std::wstring(m.head), learning)) return;
        // A spelling that already won before applying learning is not
        // necessarily tagged isLearned. Respect that choice here as well.
        const auto remembered = _learningDict.find(reading);
        const bool chosen = learning && remembered != _learningDict.end() &&
            std::find(remembered->second.begin(), remembered->second.end(), result[0].text) != remembered->second.end();
        const bool preserve = chosen || m.word || !m.listed || AddyHonorific::IsName(_mappedStat, m, result[0].text);
        if (m.word && !m.listed) return;
        size_t place = preserve ? 1 : 0;
        for (const auto stem : {m.preferred, m.other}) {
            if (stem.empty()) continue;
            std::wstring text(stem);
            text += m.Tail();
            auto it = std::find_if(result.begin(), result.end(), [&](const auto& x) { return x.text == text; });
            if (it == result.end()) {
                result.insert(result.begin() + (std::ptrdiff_t)place, CandidateItem{std::move(text), L"人名"});
            } else {
                if ((size_t)(it - result.begin()) < place) continue;
                std::rotate(result.begin() + (std::ptrdiff_t)place, it, it + 1);
            }
            ++place;
        }
    }

    // v1.2.10 (ADDY_TUNE clause1210, bits; 0 = as v1.2.9): clauses cut where no phrase ends are put together again. The text stays
    // the same; what changes are the pieces the arrow keys move over. 1 = a numeral and its counter (三|か月, 五|時まで), 2 = a
    // word and the particles or auxiliaries after it (修理|に, 今月末|までに, 初診なの|ですが), 4 = a noun and its suffix (駅員|さんに,
    // 二人|ずつ). Not ほど, くらい, 以上, 以内: the rules for the next verb look for them (六時間|以上|空けて). A word the user
    // registered keeps its clause.
    static bool FunctionWords1210(std::wstring_view t) {
        static constexpr std::wstring_view kWords[] = {
            L"は", L"が", L"を", L"に", L"で", L"と", L"も", L"の", L"へ", L"や", L"か", L"ね", L"よ", L"だ", L"な", L"から", L"まで", L"だけ",
            L"ばかり", L"しか", L"より", L"など", L"なら", L"ならば", L"です", L"でした", L"だった", L"でしょう", L"だろう",
            L"けど", L"けれど", L"って", L"こそ", L"さえ", L"のみ", L"なんて", L"なんか"};
        // (words of their own that look like a row of particles: もの, もと, ともに, なか, やや, もも)
        static constexpr std::wstring_view kNot[] = {L"もの", L"もと", L"とも", L"なか", L"やや", L"もも", L"はは", L"かも", L"かの", L"ねや", L"よが"};
        if (t.empty() || t.size() > 7 || (t[0] == L'か' && t.substr(0, 2) != L"から")) return false; // (エビと|かには)
        for (const auto n : kNot) if (t.substr(0, n.size()) == n) return false;
        std::vector<char> ok(t.size() + 1, 0);
        ok[0] = 1;
        for (size_t i = 0; i < t.size(); ++i) {
            if (!ok[i] || (i > 0 && t[i] == L'か' && t[i - 1] == L'と')) continue; // (エビ|とかには: カニ)
            for (const auto w : kWords) if (t.substr(i, w.size()) == w && !(w.size() == 1 && i > 0 && t[i - 1] == w[0])) ok[i + w.size()] = 1;
        }
        return ok[t.size()] != 0;
    }
    // What may follow a counter in the same clause: nothing, particles (三か月の), another noun (三時間, 二割増し), a few words in
    // Kana (十年ぶり, 二回に分けて). Not a verb that is written with the Kanji of a counter (何|着て, 何|話して, 何|分からない), and not
    // 第三|月曜日.
    static bool CounterTail1210(std::wstring_view counter, std::wstring_view rest) {
        if (rest.empty() || FunctionWords1210(rest)) return true;
        if (counter == L"つ") return rest[0] == L'目' || rest[0] == L'折';
        if (!StatLattice::IsHiragana(rest[0])) return rest[0] != L'曜' && !(counter == L"日" && rest[0] == L'本');
        for (const auto w : {L"に", L"だ", L"です", L"でし", L"ぶり", L"ずつ", L"ごと", L"ごろ", L"ころ", L"ほど", L"くらい", L"ぐらい", L"あり", L"まで", L"みたい", L"らし"})
            if (rest.substr(0, wcslen(w)) == w) return true;
        return false;
    }
    void JoinClauses1210(std::vector<std::wstring>& clauses) {
        const int bits = Tune(L"clause1210", 0x7fffffff);
        if (!bits || clauses.size() < 2 || _clauseHints.empty()) return;
        static constexpr std::wstring_view kDigits = L"一二三四五六七八九十百千万億兆〇零数何0123456789０１２３４５６７８９";
        static constexpr std::wstring_view kCounters[] = {
            L"回", L"階", L"か月", L"ヶ月", L"カ月", L"か所", L"か国", L"日", L"年", L"人", L"個", L"本", L"枚", L"台", L"時", L"分", L"秒", L"円", L"度", L"割",
            L"件", L"冊", L"杯", L"匹", L"頭", L"羽", L"歳", L"才", L"週", L"番", L"名", L"泊", L"錠", L"条", L"曲", L"点", L"位", L"話", L"章", L"号", L"室",
            L"歩", L"周", L"箱", L"袋", L"皿", L"種", L"組", L"束", L"軒", L"社", L"校", L"段", L"倍", L"代", L"月", L"駅", L"等", L"着", L"足", L"通", L"戸",
            L"棟", L"世帯", L"世紀", L"口", L"票", L"勝", L"敗", L"列", L"丁目", L"合", L"升", L"畳", L"坪", L"%", L"％", L"パーセント", L"キロ", L"メートル",
            L"センチ", L"ミリ", L"グラム", L"リットル", L"ページ", L"ポイント", L"トン", L"ドル", L"平方", L"つ"};
        // (spelling, reading: 君 is also きみ, 様 also よう)
        static constexpr std::pair<std::wstring_view, std::wstring_view> kSuffixes[] = {
            {L"さん", L"さん"}, {L"さま", L"さま"}, {L"様", L"さま"}, {L"くん", L"くん"}, {L"君", L"くん"}, {L"ちゃん", L"ちゃん"}, {L"たち", L"たち"}, {L"達", L"たち"},
            {L"ずつ", L"ずつ"}, {L"ごと", L"ごと"}, {L"ごろ", L"ごろ"}, {L"頃", L"ごろ"}, {L"頃", L"ころ"}};
        // (after a clause in Hiragana only what cannot begin anything else: 二時とか|に -> 二時とカニ)
        static constexpr std::wstring_view kAfterKana[] = {L"です", L"でし", L"だ", L"ので", L"のに", L"なら"};
        auto starts = [](std::wstring_view t, std::wstring_view p) { return t.substr(0, p.size()) == p; };
        auto numeral = [&](std::wstring_view t) {
            if (t.size() > 1 && std::wstring_view(L"約第計全").find(t[0]) != std::wstring_view::npos) t.remove_prefix(1);
            return !t.empty() && t.find_first_not_of(kDigits) == std::wstring_view::npos;
        };
        struct Clause { std::wstring reading, surface; bool final; }; // final: a numeral clause whose rendering is final (_numClauses)
        std::vector<Clause> v(clauses.size());
        for (size_t i = 0; i < clauses.size(); ++i) { // a reading that occurs twice has two hints: the n-th clause takes the n-th
            size_t nth = 0, seen = 0;
            for (size_t k = 0; k < i; ++k) nth += clauses[k] == clauses[i];
            v[i].reading = clauses[i];
            v[i].final = _numClauses.count(clauses[i]) != 0;
            for (const auto& h : _clauseHints) if (h.first == clauses[i]) { v[i].surface = h.second; if (seen++ == nth) break; }
        }
        auto joinAll = [&](auto&& fits, bool number) {
            std::vector<Clause> out;
            for (auto& c : v) {
                if (!out.empty() && !out.back().surface.empty() && !c.surface.empty() && !_userDict.count(out.back().reading) && !_userDict.count(c.reading) &&
                    fits(out.back(), c)) {
                    out.back().reading += c.reading;
                    out.back().surface += c.surface;
                    out.back().final = out.back().final && (c.final || !number);
                } else {
                    out.push_back(c);
                }
            }
            return out;
        };
        const size_t before = v.size();
        if (bits & 1) v = joinAll([&](const Clause& a, const Clause& b) {
            if (!numeral(a.surface)) return false;
            for (const auto c : kCounters) if (starts(b.surface, c) && CounterTail1210(c, std::wstring_view(b.surface).substr(c.size()))) return true;
            return false;
        }, true);
        if (bits & 6) {
            std::vector<Clause> w = joinAll([&](const Clause& a, const Clause& b) {
                const wchar_t e = a.surface.back();
                const std::wstring_view t = b.surface;
                const bool noun = (e >= 0x4E00 && e <= 0x9FFF) || e == L'々' || (e >= 0x30A1 && e <= 0x30FC) || StatLattice::IsAsciiAlpha(e) || kDigits.find(e) != std::wstring_view::npos;
                if ((bits & 2) && b.surface == b.reading && FunctionWords1210(t)) {
                    if (noun) return true;
                    if (StatLattice::IsHiragana(e)) for (const auto x : kAfterKana) if (starts(t, x)) return true;
                }
                if ((bits & 4) && noun && !starts(t, L"ちゃんと"))
                    for (const auto& x : kSuffixes) if (starts(t, x.first) && starts(b.reading, x.second) && (t.size() == x.first.size() || FunctionWords1210(t.substr(x.first.size())))) return true;
                return false;
            }, false);
            if (w.size() > 1) v = std::move(w); // (typed alone, した|のに stays as it is: joined it would be 下のに)
        }
        // v1.3.1 (ADDY_TUNE join131): a word of Vocab131.inc stands in one clause (夏油|傑が, 胡蝶|しのぶ): converted piece by piece, each piece
        // would be looked at without the other. 1 = names, 2 = the other words.
        if (const int join131 = _terms131 ? Tune(L"join131", 3) : 0) for (size_t i = 0; i + 1 < v.size(); ++i) {
            if (v[i].surface.empty() || v[i].final || _userDict.count(v[i].reading)) continue;
            std::wstring rd = v[i].reading, tx = v[i].surface;
            size_t until = i;
            for (size_t j = i + 1; j < v.size() && j <= i + 3 && !v[j].surface.empty() && !v[j].final && !_userDict.count(v[j].reading); ++j) {
                const size_t head = rd.size();
                rd += v[j].reading;
                tx += v[j].surface;
                bool alive = true;
                for (size_t len = head + 1; alive && len <= rd.size(); ++len) {
                    const auto f = AddyVocab::Find(std::wstring_view(rd).substr(0, len), alive, true);
                    for (const AddyVocab::Entry* e = f.first; e != f.second; ++e)
                        if (e->rid != 1 && (join131 & (e->lid >= 1920 && e->lid <= 1929 ? 1 : 2)) && starts(tx, e->surface)) until = j;
                }
            }
            if (until == i) continue;
            for (size_t j = i + 1; j <= until; ++j) { v[i].reading += v[j].reading; v[i].surface += v[j].surface; }
            v.erase(v.begin() + (std::ptrdiff_t)i + 1, v.begin() + (std::ptrdiff_t)until + 1);
        }
        if (v.size() == before) return;
        clauses.clear();
        _clauseHints.clear();
        for (const auto& c : v) {
            clauses.push_back(c.reading);
            if (!c.surface.empty()) _clauseHints.emplace_back(c.reading, c.surface);
            if (c.final) _numClauses.insert(c.reading);
        }
        _clauseList = clauses;
    }

    // v1.2.4: a numeral typed in Kana + its counter (にじかん, じゅうくにち, ごかい) is a clause of its own, written with
    // Kanji numerals. The word-frequency model reads に as the particle (車でに時間), a counter as its homophone
    // (二階 -> 二回, 十人 -> 住人, 五回 -> 誤解) or mixes 1時間 into a sentence written with 一日. NumberPhrase.h finds
    // the phrases from the reading alone (context rules, precision first); here the clauses around a phrase the
    // whole-sentence conversion did not write that way are cut again.
    // v1.2.4: two sentence openings the lattice cuts wrongly whatever follows them.
    //   しはらい|ねんどから … (news: 市は|来年度から …, when the sentence tells what the city decided)
    //   が|ちゃで …           (ガチャで …)
    void ApplySentenceRecuts(const std::wstring& reading, std::vector<std::wstring>& clauses) {
        if (clauses.size() < 2) return;
        auto hintOf = [&](const std::wstring& r) {
            for (const auto& h : _clauseHints) if (h.first == r) return h.second;
            return std::wstring();
        };
        auto starts = [](const std::wstring& s, std::wstring_view p) { return s.size() >= p.size() && s.compare(0, p.size(), p) == 0; };
        std::wstring r0, s0, r1, s1;
        if (clauses[0] == L"しはらい" && (starts(clauses[1], L"ねんど") || starts(clauses[1], L"げつから") ||
                                          starts(clauses[1], L"ねんから") || starts(clauses[1], L"しゅんから"))) {
            static constexpr std::wstring_view kCity[] = {
                L"ほうしん", L"けんとう", L"けいかく", L"はっぴょう", L"よさん", L"じょうれい", L"ほじょ", L"むしょう", L"むりょう",
                L"せいび", L"どうにゅう", L"じっし", L"みなおし", L"ぼしゅう", L"せっち", L"じょせい", L"しみん", L"じゅうみん"};
            bool city = false;
            for (auto w : kCity) if (reading.find(w) != std::wstring::npos) { city = true; break; }
            if (!city) return;
            const std::wstring h1 = hintOf(clauses[1]);
            r0 = L"しは"; s0 = L"市は";
            r1 = L"らい" + clauses[1];
            if (!h1.empty()) s1 = L"来" + h1;
        } else if (clauses[0] == L"が" && starts(clauses[1], L"ちゃ")) {
            const std::wstring rest = clauses[1].substr(2);
            static constexpr std::wstring_view kRest[] = {L"", L"で", L"を", L"が", L"は", L"の", L"に", L"も"};
            bool ok = false;
            for (auto w : kRest) if (rest == w) { ok = true; break; }
            if (!ok) return;
            r0 = L"が" + clauses[1]; s0 = L"ガチャ" + rest;
        } else {
            return;
        }
        decltype(_clauseHints) hints;
        std::vector<std::wstring> out;
        out.push_back(r0);
        hints.emplace_back(r0, s0);
        if (!r1.empty()) {
            out.push_back(r1);
            if (!s1.empty()) hints.emplace_back(r1, s1);
        }
        bool skip0 = false, skip1 = false;
        for (const auto& h : _clauseHints) {
            if (!skip0 && h.first == clauses[0]) { skip0 = true; continue; }
            if (!skip1 && h.first == clauses[1]) { skip1 = true; continue; }
            hints.push_back(h);
        }
        for (size_t i = 2; i < clauses.size(); ++i) out.push_back(clauses[i]);
        clauses = out;
        _clauseList = clauses;
        _clauseHints = std::move(hints);
        _clauseHintsTick = GetTickCount64();
    }

    // Does `text` hold a number in Kanji with its counter (五年, 三十分)? Not the words that are always written so (一人, 二度, 一番, 十分な).
    static bool CountedKanji1211(std::wstring_view text, std::wstring_view reading, size_t before = (size_t)-1) { // before: the number has to begin there
        static constexpr std::wstring_view kNumerals = L"一二三四五六七八九十百千万億", kCounter = L"年月日時分秒週回件円本枚台匹頭歳才度階軒倍割冊杯番名泊個箱袋皿か";
        for (size_t i = 0; i < text.size() && i < before; ++i) {
            if (kNumerals.find(text[i]) == std::wstring_view::npos || (i && text[i - 1] >= 0x4E00 && text[i - 1] <= 0x9FFF)) continue;
            size_t e = i;
            while (e < text.size() && kNumerals.find(text[e]) != std::wstring_view::npos) ++e;
            if (e < text.size() && kCounter.find(text[e]) != std::wstring_view::npos) {
                const std::wstring_view n = text.substr(i, e - i), c = text.substr(e);
                const bool word = (n == L"一" && (std::wstring_view(L"度番日本杯回件分").find(c[0]) != std::wstring_view::npos || (c[0] == L'時' && c.substr(0, 2) != L"時間"))) ||
                                  (n == L"二" && c[0] == L'度') || (n == L"十" && c[0] == L'分' && reading.find(L"じゅうぶん") != std::wstring_view::npos) ||
                                  (c[0] == L'か' && c.substr(0, 2) != L"か月" && c.substr(0, 2) != L"か所" && c.substr(0, 2) != L"か国");
                if (!word) return true;
            }
            i = e;
        }
        return false;
    }

#include "Grammar137.inc"
#include "Lexical138.inc"
#include "Boundaries137.inc"

    void ApplyNumberPhrases(const std::wstring& reading, std::vector<std::wstring>& clauses, bool useMsImeFallback) {
        if (reading.size() < 2 || clauses.empty()) return;
        std::vector<size_t> start(clauses.size() + 1, 0);
        for (size_t i = 0; i < clauses.size(); ++i) {
            if (reading.compare(start[i], clauses[i].size(), clauses[i]) != 0) return; // the clauses must tile the reading
            start[i + 1] = start[i] + clauses[i].size();
        }
        if (start.back() != reading.size()) return;
        std::vector<AddyNum::Phrase> phrases = NumberPhrases(reading, (AddyNum::gNum128 & 1) != 0);  // (v1.2.8: with 三日|以上)
        if (phrases.empty()) return;
        for (const auto& ph : phrases) if (ph.begin >= ph.end || ph.end > reading.size() || ph.kanji.empty()) return;
        for (size_t q = 1; q < phrases.size(); ++q) if (phrases[q].begin < phrases[q - 1].end) return;

        struct Piece { std::wstring reading, surface; bool number; };
        std::vector<std::wstring> surf(clauses.size());
        for (size_t i = 0; i < clauses.size(); ++i) {
            for (const auto& h : _clauseHints) if (h.first == clauses[i]) { surf[i] = h.second; break; }
        }
        // v1.2.10 (num1210 bit 128): a reading that occurs twice (午後|に|じから|に|変更) has two hints; the n-th clause takes the n-th.
        if (AddyNum::gNum1210 & 128) {
            for (size_t i = 1; i < clauses.size(); ++i) {
                size_t nth = 0, seen = 0;
                for (size_t k = 0; k < i; ++k) if (clauses[k] == clauses[i]) ++nth;
                if (!nth) continue;
                for (const auto& h : _clauseHints) if (h.first == clauses[i] && seen++ == nth) { surf[i] = h.second; break; }
            }
        }
        const int counter137 = Tune(L"counter137", 3);
        if (counter137 && !ContainsAnyDigit(reading)) {
            phrases.erase(std::remove_if(phrases.begin(), phrases.end(), [&](const auto& ph) {
                return ConflictsWithWord137(reading, ph, clauses, surf, start, counter137);
            }), phrases.end());
            if (phrases.empty()) return;
        }
        // How the whole-sentence conversion wrote each phrase: 'K' = Kanji numerals, 'A' = Arabic digits, 'X' = neither.
        auto regionOf = [&](const AddyNum::Phrase& ph, size_t& ci, size_t& cj) {
            ci = 0;
            while (start[ci + 1] <= ph.begin) ++ci;
            cj = ci;
            while (start[cj + 1] < ph.end) ++cj;
        };
        std::vector<wchar_t> state(phrases.size(), L'X');
        bool anyKanji = false, anyOther = false;
        for (size_t q = 0; q < phrases.size(); ++q) {
            size_t ci, cj;
            regionOf(phrases[q], ci, cj);
            std::wstring rs;
            for (size_t k = ci; k <= cj; ++k) rs += surf[k];
            const size_t kanjiAt = rs.find(phrases[q].kanji);
            if (kanjiAt != std::wstring::npos) {
                state[q] = L'K';
                // 昼休み|二十五|分だけ where the phrase is じゅうごふん (the に before it is the particle): the conversion
                // read a longer number, so the clause is cut again.
                static constexpr std::wstring_view kNumerals = L"一二三四五六七八九十百千万億〇0123456789０１２３４５６７８９";
                if (kanjiAt > 0 && kNumerals.find(rs[kanjiAt - 1]) != std::wstring_view::npos && phrases[q].begin > 0 &&
                    reading[phrases[q].begin - 1] == L'に')
                    state[q] = L'X';
            }
            else if (!phrases[q].arabic.empty() && rs.find(phrases[q].arabic) != std::wstring::npos && ci == cj) state[q] = L'A';
            // 'D' = digits in a form this module does not write (103万円の壁, a registered word): left as it is.
            if (state[q] == L'X' && !phrases[q].typed && rs.find_first_of(L"0123456789０１２３４５６７８９") != std::wstring::npos) state[q] = L'D';
            // (… and a clause the sentence conversion gave no rendering for: a registered word such as 103万円の壁
            //  comes from the dictionary lookup of the clause itself.)
            for (size_t k = ci; k <= cj; ++k) if (surf[k].empty() && state[q] == L'X') state[q] = L'D';
            // v1.2.10 (num1210 bit 128): digits cut from their counter (3時間|目), and a one-letter clause of the number whose
            // reading stands elsewhere in the sentence too (午後|に|時から|に|変更; clauses are looked up by reading): cut again.
            if ((AddyNum::gNum1210 & 128) && ci != cj) {
                if (state[q] == L'D' && phrases[q].kanji.back() == L'目' && !phrases[q].arabic.empty() && rs.find(phrases[q].arabic) != std::wstring::npos) state[q] = L'X';
                for (size_t k = ci; k <= cj && state[q] == L'K'; ++k)
                    for (size_t m = 0; m < clauses.size(); ++m)
                        if ((m < ci || m > cj) && clauses[m] == clauses[k] && surf[m] != surf[k]) { state[q] = L'X'; break; }
            }
            if (state[q] == L'A' || state[q] == L'D') anyOther = true; else anyKanji = true;
        }
        // A sentence the conversion wrote with digits throughout keeps them (2時間 … 3回); a mixed one is unified.
        // (numKeepDigits=0 unifies such a sentence to Kanji numerals too; the tuning corpora score the same either way.)
        // v1.2.11 (num1211): ... also with a numeral the phrases do not cover, because the conversion had it right (五年使った … 1時間).
        if (!anyKanji && anyOther && Tune(L"num1211", 1) != 0) {
            for (size_t k = 0; k < clauses.size() && !anyKanji; ++k) {
                bool covered = false;
                for (const auto& ph : phrases) covered |= start[k] < ph.end && start[k + 1] > ph.begin;
                // (the counter may still be a clause of its own: 五|年)
                anyKanji = !covered && CountedKanji1211(k + 1 < clauses.size() ? surf[k] + surf[k + 1].substr(0, 2) : surf[k], clauses[k], surf[k].size());
            }
        }
        // ... and the other way round: digits with a counter outside the phrases beside Kanji numerals (今まで2時間 … 三十分で).
        std::vector<char> unified(clauses.size(), 0);
        bool changed = false;
        if (anyKanji && Tune(L"num1211", 1) != 0) {
            for (size_t k = 0; k < clauses.size(); ++k) {
                bool covered = ContainsAnyDigit(clauses[k]);
                for (const auto& ph : phrases) covered |= start[k] < ph.end && start[k + 1] > ph.begin;
                const size_t at = covered ? std::wstring::npos : surf[k].find_first_of(L"0123456789");
                if (at == std::wstring::npos) continue;
                const size_t end = surf[k].find_first_not_of(L"0123456789", at);
                if (end == std::wstring::npos || std::wstring_view(L"時分日年週月人回か個件円本枚台匹歳階度割冊杯番名泊箱袋皿").find(surf[k][end]) == std::wstring_view::npos ||
                    surf[k].find_first_of(L"0123456789", end) != std::wstring::npos) continue;
                surf[k] = DigitsToKanjiNumerals(surf[k]);
                unified[k] = 1;
                changed = true;
            }
        }
        if (!anyKanji && Tune(L"numKeepDigits", 1) != 0) return;

        // A remainder of a cut clause is segmented on its own (the hints of the sentence are kept aside meanwhile).
        auto segmentPart = [&](const std::wstring& text, std::vector<Piece>& out) {
            if (text.empty()) return;
            auto keepList = std::move(_clauseList);
            auto keepHints = std::move(_clauseHints);
            const std::vector<std::wstring> part = SegmentIntoClausesCore(text, useMsImeFallback);
            for (const auto& r : part) {
                Piece p{ r, L"", false };
                for (const auto& h : _clauseHints) if (h.first == r) { p.surface = h.second; break; }
                out.push_back(std::move(p));
            }
            _clauseList = std::move(keepList);
            _clauseHints = std::move(keepHints);
        };
        // The particles / suffixes that stay in the number's clause, and how they are written.
        auto tailSurface = [](std::wstring_view tail, std::wstring& out) {
            static constexpr std::pair<std::wstring_view, std::wstring_view> kTail[] = {
                {L"いじょう", L"以上"}, {L"いない", L"以内"}, {L"くらい", L"くらい"}, {L"ぐらい", L"ぐらい"}, {L"でした", L"でした"},
                {L"だった", L"だった"}, {L"はん", L"半"}, {L"すぎ", L"過ぎ"}, {L"まえ", L"前"}, {L"いか", L"以下"}, {L"ぶん", L"分"},
                {L"ごろ", L"ごろ"}, {L"ほど", L"ほど"}, {L"ずつ", L"ずつ"}, {L"だけ", L"だけ"}, {L"しか", L"しか"}, {L"から", L"から"},
                {L"まで", L"まで"}, {L"より", L"より"}, {L"です", L"です"}, {L"って", L"って"}, {L"けど", L"けど"}, {L"め", L"目"},
                {L"だ", L"だ"}, {L"に", L"に"}, {L"は", L"は"}, {L"が", L"が"}, {L"を", L"を"}, {L"で", L"で"}, {L"の", L"の"},
                {L"も", L"も"}, {L"と", L"と"}, {L"へ", L"へ"}, {L"や", L"や"}, {L"か", L"か"}, {L"ね", L"ね"}, {L"よ", L"よ"}};
            // v1.2.9 (num129 bit 64): more function words written in kana (火曜なら, いっぱいになった, 三時には)
            static constexpr std::wstring_view kTail129[] = {
                L"ならば", L"なら", L"には", L"では", L"でも", L"とか", L"じゃ", L"なので", L"なのに", L"になった", L"になって",
                L"になる", L"になり", L"になれ", L"になっ", L"なった", L"なって", L"なる"};
            out.clear();
            if (tail.size() > 6) return false;
            while (!tail.empty()) {
                bool hit = false;
                if ((AddyNum::gNum1210 & 128) && tail.size() >= 3 && tail.substr(0, 3) == L"あたり") {  // v1.2.10: 一個|あたり
                    out.append(L"あたり");
                    tail.remove_prefix(3);
                    hit = true;
                }
                if (!hit && (AddyNum::gNum129 & 64)) {
                    for (const auto t : kTail129) {
                        if (tail.size() >= t.size() && tail.substr(0, t.size()) == t) {
                            out.append(t);
                            tail.remove_prefix(t.size());
                            hit = true;
                            break;
                        }
                    }
                }
                if (!hit)
                for (const auto& t : kTail) {
                    if (tail.size() >= t.first.size() && tail.substr(0, t.first.size()) == t.first) {
                        out.append(t.second);
                        tail.remove_prefix(t.first.size());
                        hit = true;
                        break;
                    }
                }
                if (!hit) return false;
            }
            return true;
        };

        std::vector<Piece> out;
        // v1.2.10 (num1210 bit 128): になった after a number is no 担った.
        if (AddyNum::gNum1210 & 128) {
            for (const auto& ph : phrases)
                for (size_t k = 0; k < clauses.size(); ++k) {
                    if (start[k] == ph.end && clauses[k].size() >= 3 && !surf[k].empty() && surf[k][0] != L'に' &&
                        (clauses[k].compare(0, 4, L"になった") == 0 || clauses[k].compare(0, 4, L"になって") == 0 || clauses[k].compare(0, 4, L"になりま") == 0 ||
                         clauses[k] == L"になり" || clauses[k] == L"になる") &&
                        clauses[k].find_first_not_of(L"になってたりるまいしすよねとかがので") == std::wstring::npos) {
                        surf[k] = clauses[k];
                        changed = true;
                    } else if (start[k] == ph.end && clauses[k].compare(0, 3, L"あたり") == 0 && surf[k].compare(0, 2, L"辺り") == 0) {  // 一個|辺り
                        surf[k] = L"あたり" + surf[k].substr(2);
                        changed = true;
                    }
                }
        }
        size_t ci = 0, pi = 0;
        while (ci < clauses.size()) {
            while (pi < phrases.size() && phrases[pi].end <= start[ci]) ++pi;
            if (pi == phrases.size() || phrases[pi].begin >= start[ci + 1]) {
                out.push_back(Piece{ clauses[ci], surf[ci], unified[ci] != 0 });
                ++ci;
                continue;
            }
            // The clauses ci..cj hold the phrases pi..pj.
            size_t cj = ci, pj = pi;
            for (;;) {
                while (start[cj + 1] < phrases[pj].end) ++cj;
                if (pj + 1 < phrases.size() && phrases[pj + 1].begin < start[cj + 1]) { ++pj; continue; }
                break;
            }
            bool allKanji = true;
            for (size_t q = pi; q <= pj; ++q) if (state[q] != L'K' && state[q] != L'D') allKanji = false;
            bool anyDigits = false;
            for (size_t q = pi; q <= pj; ++q) if (state[q] == L'D') anyDigits = true;
            if (allKanji) {
                for (size_t k = ci; k <= cj; ++k) {
                    out.push_back(Piece{ clauses[k], surf[k], false });
                    // Only a clause that is little more than the number keeps its rendering as final
                    // (いちどみていただけますか still goes through the rules: 一度診ていただけますか).
                    size_t covered = 0;
                    for (size_t q = pi; q <= pj; ++q) {
                        const size_t b = phrases[q].begin > start[k] ? phrases[q].begin : start[k];
                        const size_t e = phrases[q].end < start[k + 1] ? phrases[q].end : start[k + 1];
                        if (e > b) covered += e - b;
                    }
                    if (!surf[k].empty() && !anyDigits && clauses[k].size() <= covered + 4) _numClauses.insert(clauses[k]);
                }
            } else if (ci == cj && pi == pj && state[pi] == L'A') {
                // 1時間 in a sentence that also has Kanji numerals: the same clause, with 一時間.
                std::wstring s = surf[ci];
                const size_t at = s.find(phrases[pi].arabic);
                s.replace(at, phrases[pi].arabic.size(), phrases[pi].kanji);
                out.push_back(Piece{ clauses[ci], s, true });
                changed = true;
            } else {
                changed = true;
                size_t pos = start[ci];
                for (size_t q = pi; q <= pj; ++q) {
                    const AddyNum::Phrase& ph = phrases[q];
                    if (ph.begin > pos) {
                        const std::wstring leftReading = reading.substr(pos, ph.begin - pos);
                        bool derived = false;
                        if (q == pi) {
                            // コップに|はいの -> コップ + にはいの: the first clause's rendering minus the Kana that moved
                            const std::wstring moved = clauses[ci].substr(ph.begin - start[ci]);
                            const std::wstring& h1 = surf[ci];
                            bool movedKana = !moved.empty();
                            if (!h1.empty() && h1.size() > moved.size() && movedKana &&
                                h1.compare(h1.size() - moved.size(), moved.size(), moved) == 0) {
                                out.push_back(Piece{ leftReading, h1.substr(0, h1.size() - moved.size()), false });
                                derived = true;
                            }
                        }
                        // v1.2.9 (num129 bit 64): a lone particle between two phrases goes with the one before it (火曜|か|木曜)
                        if (!derived && (AddyNum::gNum129 & 64) && leftReading.size() == 1 && !out.empty() && out.back().number &&
                            !out.back().surface.empty() && std::wstring_view(L"かとやもはがをでの").find(leftReading[0]) != std::wstring_view::npos) {
                            out.back().reading += leftReading;
                            out.back().surface += leftReading;
                            derived = true;
                        }
                        // A lone に before the number is the particle of the clause before it (昼休み + に | 十五分だけ).
                        if (!derived && leftReading == L"に") {
                            if (!out.empty() && !out.back().number) {
                                out.back().reading += leftReading;
                                if (!out.back().surface.empty()) out.back().surface += leftReading;
                            } else {
                                out.push_back(Piece{ leftReading, leftReading, false });
                            }
                            derived = true;
                        }
                        // v1.2.8 (num128 bit 1): a lone ご before the number is 後 of the noun before it (商品到着後|八日以内).
                        if (!derived && leftReading == L"ご" && (AddyNum::gNum128 & 1) && !out.empty() && !out.back().number &&
                            !out.back().surface.empty() && !StatLattice::IsHiragana(out.back().surface.back())) {
                            out.back().reading += leftReading;
                            out.back().surface += L"後";
                            derived = true;
                        }
                        if (!derived) segmentPart(leftReading, out);
                    }
                    const size_t tailEnd = q < pj ? phrases[q + 1].begin : start[cj + 1];
                    const std::wstring tail = reading.substr(ph.end, tailEnd - ph.end);
                    std::wstring ts;
                    if (tailSurface(tail, ts)) {
                        out.push_back(Piece{ reading.substr(ph.begin, tailEnd - ph.begin), ph.kanji + ts, true });
                    } else if ((AddyNum::gNum129 & 128) && tail.size() >= 2 && tailEnd == start[cj + 1] && ph.end >= start[cj] &&
                               surf[cj].size() > tail.size() &&
                               surf[cj].compare(surf[cj].size() - tail.size(), tail.size(), tail) == 0) {
                        // v1.2.9 (num129 bit 128): the sentence conversion wrote the rest of the clause in kana
                        // (述懐|している -> 十回|している): it keeps that rendering (alone it would read 知ている).
                        out.push_back(Piece{ reading.substr(ph.begin, ph.end - ph.begin), ph.kanji, true });
                        out.push_back(Piece{ tail, tail, false });
                    } else if ((AddyNum::gNum128 & 256) && q == pj && !tail.empty() && cj + 1 < clauses.size() &&
                               (pj + 1 >= phrases.size() || phrases[pj + 1].begin >= start[cj + 2]) &&
                               std::wstring_view(L"がをはにでもとのへや").find(tail.back()) == std::wstring_view::npos &&
                               clauses[cj + 1].find_first_not_of(L"がをはにでもとのへやかよね、。") != std::wstring::npos) {
                        // v1.2.8 (num128 bit 256): the rest of a cut clause is no word of its own (五羽|かい + はじめました):
                        // it is segmented together with the clause after it (五羽|飼い始めました).
                        out.push_back(Piece{ reading.substr(ph.begin, ph.end - ph.begin), ph.kanji, true });
                        segmentPart(tail + clauses[cj + 1], out);
                        ++cj;
                    } else {
                        out.push_back(Piece{ reading.substr(ph.begin, ph.end - ph.begin), ph.kanji, true });
                        segmentPart(tail, out);
                    }
                    pos = tailEnd;
                }
            }
            ci = cj + 1;
            pi = pj + 1;
        }
        if (!changed) return;
        clauses.clear();
        _clauseList.clear();
        _clauseHints.clear();
        for (const auto& p : out) {
            if (p.reading.empty()) continue;
            clauses.push_back(p.reading);
            if (!p.surface.empty()) _clauseHints.emplace_back(p.reading, p.surface);
            if (p.number) _numClauses.insert(p.reading);
        }
        _clauseList = clauses;
        _clauseHintsTick = GetTickCount64();
    }

    std::vector<std::wstring> SegmentIntoClausesCore(const std::wstring& reading, bool useMsImeFallback) {
        std::vector<std::wstring> clauses;
        _clauseHints.clear();
        _clauseList.clear();
        _clauseHintsTick = GetTickCount64();
        if (reading.empty()) return clauses;

        // 0. v1.2.1: statistical whole-sentence conversion (word frequency cost + POS connection cost).
        //    It replaces the heuristic lattice below whenever addy_stat.bin is installed.
        StatResult stat;
        StatLattice statLat;
        const bool hasStat = StatDecode(reading, stat, statLat, true, true) && !stat.segments.empty();
        bool statHasUser = false;
        if (hasStat) {
            for (const auto& sg : stat.segments) if (sg.hasUserWord) { statHasUser = true; break; }
        }

        // 1. Mozc-style Viterbi DP Lattice first if reading contains any user-registered word!
        //    (v1.2.1: with the statistical model installed it still runs when it is the base of the MS-IME-off
        //    hybrid - Addy's tuned spellings, corrected by the model where they are clearly wrong.)
        std::vector<ViterbiNode> vpath;
        bool hasVit = (!hasStat || statTuning.addyBase) && ViterbiDecode(reading, vpath);
        bool vitHasUser = statHasUser;
        bool oldHasUser = false; // Addy's own path contains a user / learned word: it is kept as it is
        if (hasVit) {
            for (const auto& nd : vpath) {
                if (nd.kind == 1) { vitHasUser = true; oldHasUser = true; break; }
            }
        }

        // 2. Try MS-IME IFELanguage plural-clause morphological segmentation (when no user word overrides it)
        if (!vitHasUser && useMsImeFallback && reading.size() >= 2) {
            InitMsIme();
            if (_feLang) {
                ADDY_MORRSLT* pRes = nullptr;
                HRESULT hr = _feLang->GetJMorphResult(
                    FELANG_REQ_CONV,
                    FELANG_CMODE_PLAURALCLAUSE | FELANG_CMODE_PHRASEPREDICT | FELANG_CMODE_BESTFIRST,
                    (INT)reading.size(), reading.c_str(), nullptr, &pRes);
                if (SUCCEEDED(hr) && pRes) {
                    if (pRes->cWDD >= 2 && pRes->pWDD != nullptr) {
                        size_t covered = 0;
                        bool valid = true;
                        std::vector<std::wstring> msClauses;
                        std::vector<std::wstring> msSurf;   // MS-IME display text of each clause ("" = unknown)
                        const std::wstring msOut = (pRes->pwchOutput && pRes->cchOutput > 0)
                            ? std::wstring(pRes->pwchOutput, pRes->cchOutput) : std::wstring();
                        // v1.2.0-pre.13: pWDD entries are WORDS (morphemes), not bunsetsu. A new clause starts only
                        // where MS-IME sets fPhrase; following words (particles, auxiliaries, inflections) are merged
                        // into the current clause. (Treating every word as a clause produced 今|置|他 for いまおきた.)
                        for (int i = 0; i < pRes->cWDD; ++i) {
                            size_t pos = pRes->pWDD[i].wReadPos;
                            size_t len = pRes->pWDD[i].cchRead;
                            if (len == 0 || pos + len > reading.size() || pos < covered) {
                                valid = false;
                                break;
                            }
                            if (pos > covered) {
                                msClauses.push_back(reading.substr(covered, pos - covered));
                                msSurf.emplace_back();
                            }
                            bool startsPhrase = pRes->pWDD[i].fPhrase || msClauses.empty() || pos > covered;
                            std::wstring disp;
                            size_t dpos = pRes->pWDD[i].wDispPos, dlen = pRes->pWDD[i].cchDisp;
                            bool dispOk = dlen > 0 && dpos + dlen <= msOut.size();
                            if (dispOk) disp = msOut.substr(dpos, dlen);
                            if (startsPhrase) {
                                msClauses.push_back(reading.substr(pos, len));
                                msSurf.push_back(dispOk ? disp : std::wstring());
                            } else {
                                msClauses.back().append(reading, pos, len);
                                if (dispOk && !msSurf.back().empty()) msSurf.back() += disp;
                                else msSurf.back().clear();
                            }
                            covered = pos + len;
                        }
                        if (valid && covered < reading.size()) {
                            msClauses.push_back(reading.substr(covered));
                            msSurf.emplace_back();
                        }
                        // pre.13 10k sim: MS-IME splits curated words it does not know (わんおんわん -> わん|おん|わん).
                        // Re-join 2-4 adjacent clauses whose concatenation (minus a trailing particle) is a
                        // non-ambiguous trending entry; the merged clause gets no MS hint so Addy decides.
                        if (valid) {
                            static constexpr std::wstring_view kTailParticles = L"はがをにのでともへや";
                            for (size_t i = 0; i + 1 < msClauses.size(); ++i) {
                                std::wstring cat = msClauses[i];
                                for (size_t j = i + 1; j < msClauses.size() && j <= i + 3; ++j) {
                                    cat += msClauses[j];
                                    bool hit = false;
                                    for (size_t strip = 0; strip <= 1 && strip < cat.size(); ++strip) {
                                        if (strip && kTailParticles.find(cat.back()) == std::wstring_view::npos) break;
                                        std::wstring_view key(cat.data(), cat.size() - strip);
                                        if (key.size() < 4) break;
                                        const auto* e = AddyTrending::Find(key);
                                        if (e && !e->ambiguous) { hit = true; break; }
                                    }
                                    if (hit) {
                                        msClauses[i] = cat;
                                        msSurf[i].clear();
                                        msClauses.erase(msClauses.begin() + (std::ptrdiff_t)i + 1, msClauses.begin() + (std::ptrdiff_t)j + 1);
                                        msSurf.erase(msSurf.begin() + (std::ptrdiff_t)i + 1, msSurf.begin() + (std::ptrdiff_t)j + 1);
                                        break;
                                    }
                                }
                            }
                            // pre.13 10k sim round 2: conditional なら after a predicate is not the city 奈良
                            // (いく|ならえきから -> 行く奈良駅から). Move なら into the predicate clause.
                            static constexpr std::wstring_view kPredEnd = L"うくぐすつぬぶむるただい";
                            for (size_t i = 1; i < msClauses.size(); ++i) {
                                const std::wstring& pr = msClauses[i - 1];
                                if (msClauses[i].size() < 2 || msClauses[i].compare(0, 2, L"なら") != 0) continue;
                                if (msSurf[i].empty() || msSurf[i][0] != L'奈') continue;
                                if (pr.size() < 2 || kPredEnd.find(pr.back()) == std::wstring_view::npos) continue;
                                msClauses[i - 1] += L"なら";
                                if (!msSurf[i - 1].empty()) msSurf[i - 1] += L"なら";
                                msClauses[i].erase(0, 2);
                                msSurf[i].clear();
                                if (msClauses[i].empty()) {
                                    msClauses.erase(msClauses.begin() + (std::ptrdiff_t)i);
                                    msSurf.erase(msSurf.begin() + (std::ptrdiff_t)i);
                                }
                            }
                        }
                        // v1.2.1: where MS-IME and the statistical engine disagree, the model's cost margin decides.
                        if (valid && hasStat) ArbitrateMsWithStat(reading, msClauses, msSurf, stat, statLat, statTuning.overrideMargin, true,
                                                                  statTuning.overrideUnreachable);
                        // v1.2.1 three-way: what Addy alone would write (its own lattice, corrected by the model) is
                        // compared with MS-IME's rendering, region by region.
                        if (valid && hasStat && hasVit && !vpath.empty() && msClauses.size() >= 2 && TriArbitrationOn()) {
                            std::vector<std::wstring> adClauses, adSurfs, ownClauses, ownSurfs;
                            std::vector<char> adLocked, adReplaced;
                            GroupViterbiClauses(vpath, adClauses, adSurfs);
                            ownClauses = adClauses;
                            ownSurfs = adSurfs;
                            std::vector<StatArbRecord> msLog;
                            if (statArbLogOn) msLog.swap(statArbLog);
                            const int hy = AddyHybrid(reading, vpath, stat, statLat, oldHasUser, adClauses, adSurfs, &adLocked, &adReplaced);
                            if (statArbLogOn) statArbLog.swap(msLog);
                            if (hy > 0) ArbitrateMsWithAddy(reading, msClauses, msSurf, adClauses, adSurfs, ownClauses, ownSurfs,
                                                            adReplaced, adLocked, stat, statLat);
                        }
                        if (valid && msClauses.size() >= 2) {
                            _clauseList = msClauses;
                            for (size_t ci = 0; ci < msClauses.size(); ++ci) {
                                if (!msSurf[ci].empty()) _clauseHints.emplace_back(msClauses[ci], msSurf[ci]);
                            }
                            CoTaskMemFree(pRes);
                            return msClauses;
                        }
                    }
                    CoTaskMemFree(pRes);
                }
            }
        }

        // 3a. v1.2.1: clauses and per-clause sentence-context hints from the statistical engine alone
        //     (when Addy's own lattice is not the base, or it found no path).
        auto statOnly = [&]() {
            clauses.clear();
            for (const auto& sg : stat.segments) clauses.push_back(sg.reading);
            _clauseList = clauses;
            if (clauses.size() >= 2 || statTuning.singleClauseHint) {
                for (const auto& sg : stat.segments) _clauseHints.emplace_back(sg.reading, sg.surface);
            }
        };
        if (hasStat && !(hasVit && !vpath.empty())) { statOnly(); return clauses; }

        // 3. Group Viterbi DP Lattice nodes into natural Japanese bunsetsu (Content + trailing Particles/Aux)
        if (hasVit && !vpath.empty()) {
            std::vector<std::wstring> surfs;
            GroupViterbiClauses(vpath, clauses, surfs);
            // v1.2.1 hybrid: the statistical model re-reads Addy's own rendering and replaces the regions it finds
            // clearly worse than its own (運動か伊野尾弁当 -> 運動会のお弁当), keeping Addy's tuned spellings elsewhere.
            if (hasStat) {
                const std::vector<std::wstring> addySurfs = surfs;
                const int hy = AddyHybrid(reading, vpath, stat, statLat, oldHasUser, clauses, surfs);
                // v1.2.10 (ADDY_TUNE solo1210, bits; 0 = as v1.2.9): one clause typed on its own (どうぞ, ときは, 数字).
                // Until v1.2.9 Convert()'s own first candidate decided (ドウゾ, トキハ, 数次). 1 = the model's text is its
                // sentence hint like that of a clause inside a sentence, 2 = also where Addy's word comes from its
                // buzzword / net dictionaries or is unknown to the model, 4 = also where the model cuts it in two.
                const int solo = Tune(L"solo1210", _rankSolo ? 7 : 0x7fffffff); // (v1.2.11: 8 and 16 are weighed by the ranker)
                if ((solo & 1) && clauses.size() == 1 && !oldHasUser && !statHasUser && (hy > 0 || (solo & 2)) &&
                    stat.segments.size() <= (size_t)((solo & 4) ? 2 : 1)) {
                    _clauseList = clauses;
                    _soloReplaced = hy > 0 && surfs != addySurfs; // the model clearly beat Addy's own word (ビザ / VISA, パス / PAS)
                    // 8 = ... but a noun Addy's own dictionary holds as a whole (日本史, 小野市, 三島市) stays before the same reading put
                    // together from pieces (日本士, 斧し, 見しまし), unless the model finds it far less probable (soloOwn) or the
                    // example texts clearly speak for the pieces (時間後, not 時間語; soloOwnUse, 1/100 nat).
                    std::wstring text = stat.Text();
                    int ownMax = (solo & 8) ? Tune(L"soloOwn", 1500) : 0;
                    // (A clause that ends in a particle or an auxiliary is no heap of pieces: よう|だ, not 山田; 彼方|に, not 金谷.)
                    if (!stat.words.empty()) {
                        const uint8_t g = _mappedStat.GroupOf(stat.words.back().lid);
                        if (g == MappedStatDict::G_AUX || g == MappedStatDict::G_PARTICLE) ownMax = std::min(ownMax, Tune(L"soloOwnGram", 700));
                    }
                    if (ownMax > 0 && vpath.size() == 1 && addySurfs.size() == 1 && stat.words.size() >= 2 && addySurfs[0] != text && !VerbForm1210(stat.words)) { // (寝方, not 根方)
                        const int own = statLat.ConstrainedCost(0, reading.size(), addySurfs[0]);
                        bool noun = addySurfs[0].size() >= 2;
                        for (wchar_t ch : addySurfs[0]) noun &= (ch >= 0x4E00 && ch <= 0x9FFF) || ch == L'々' || ch == L'ヶ' || ch == L'ケ';
                        if (noun && own < StatLattice::kInf && own - statLat.BestCost() <= ownMax &&
                            (!_mappedUse.IsOpen() || (_mappedUse.Cost(addySurfs[0], false, false) - _mappedUse.Cost(text, false, false)) * 100.0 <= Tune(L"soloOwnUse", 200))) text = addySurfs[0];
                    }
                    // 16 = ... and an inflected verb of Addy's own (渡しそう, 拾うと) stays before other words (私層, 披露と) if the model finds it as
                    // probable (soloVerb), or nearly so and the texts speak for it (soloVerbUse).
                    if ((solo & 16) && UseLeft().empty() && addySurfs.size() == 1 && addySurfs[0] != text) {
                        StatResult own;
                        const int cost = statLat.ConstrainedCost(0, reading.size(), addySurfs[0], &own);
                        if (cost < StatLattice::kInf && VerbForm1210(own.words) && !VerbForm1210(stat.words) &&
                            (cost - statLat.BestCost() <= Tune(L"soloVerb", 100) || (cost - statLat.BestCost() <= Tune(L"soloVerbUse", 500) && _mappedUse.Cost(addySurfs[0], false, false) < _mappedUse.Cost(text, false, false)))) text = addySurfs[0];
                    }
                    _clauseHints.emplace_back(clauses[0], text);
                    return clauses;
                }
                if (hy < 0) { statOnly(); return clauses; }
                if (hy > 0) {
                    _clauseList = clauses;
                    // A single clause (one word / one short phrase) had no sentence hint in v1.2.0: Convert()'s own
                    // first candidate decided. That stays so unless the model actually replaced Addy's rendering.
                    if (clauses.size() >= 2 || (statTuning.singleClauseHint && surfs != addySurfs)) {
                        for (size_t ci = 0; ci < clauses.size(); ++ci) {
                            if (!surfs[ci].empty()) _clauseHints.emplace_back(clauses[ci], surfs[ci]);
                        }
                    }
                    return clauses;
                }
            }
            // pre.13 sim: Addy's own whole-sentence Viterbi surfaces are the sentence-context hint when MS-IME
            // is off or did not segment (MS-IME off: DEV 67.7% -> 71.9%, holdout 59.9% -> 64.1%).
            if (clauses.size() >= 2) {
                _clauseList = clauses;
                for (size_t ci = 0; ci < clauses.size(); ++ci) _clauseHints.emplace_back(clauses[ci], surfs[ci]);
            }
            if (!clauses.empty()) return clauses;
        }

        clauses.push_back(reading);
        return clauses;
    }

    // One verb with a Kanji and its endings (渡し|そう, 勝た|なくて|も|いい, 頼み|方). Not its stem before a particle, which is a noun as often as
    // not (買い|に: 海に, 生じ|が: 障子が, but 食べ|ながら), and not 切って|は (切手は) or 取付け工事|の (a verb at its beginning only).
    bool VerbForm1210(const std::vector<StatWord>& words) const {
        using D = MappedStatDict;
        if (words.size() < 2 || (words.size() == 2 && words[1].surface == L"に")) return false;
        const uint8_t first = _mappedStat.GroupOf(words[0].lid);
        const int strict = Tune(L"verbFormStrict", 255);
        const auto one = [](const std::wstring& s, std::wstring_view of) { return s.size() == 1 && of.find(s[0]) != std::wstring_view::npos; };
        if ((strict & 1) && _mappedStat.GroupOf(words[0].rid) != first && _mappedStat.GroupOf(words[0].rid) != D::G_VERB_DEP && _mappedStat.GroupOf(words[0].rid) != D::G_AUX) return false;
        const std::wstring& next = words[1].surface;
        if (StatLattice::RenyouVerb(words[0].lid)) {
            if ((strict & 2) && (one(next, L"がのをとやへはも") || next[0] == L'で' || next[0] == L'だ')) return false; // (起き|だよ: 沖だよ)
            // 鳴り|て (なり手): old Japanese
            if ((strict & 8) && StatLattice::GodanVerb(words[0].lid) && words[0].surface.back() != L'し' && (next[0] == L'て' || (next[0] == L'た' && (next.size() == 1 || one(next.substr(1, 1), L"らりろ"))))) return false;
        }
        if ((strict & 4) && one(words.back().surface, L"はがをの") && one(words[words.size() - 2].surface, L"てで")) return false;
        if (first != D::G_VERB && !(first == D::G_ADJ && (Tune(L"useVerbForm", 7) & 2))) return false; // (or an adjective: 赤い|し, 太い|ね)
        if (!HasKanji(words[0].surface) || OddForm1210(words, strict)) return false;
        for (size_t i = 1; i < words.size(); ++i) {
            const uint8_t g = _mappedStat.GroupOf(words[i].lid);
            if ((g == D::G_VERB || g == D::G_ADJ) && (words[i - 1].surface == L"て" || words[i - 1].surface == L"で" || words[i - 1].surface == L"も" || words[i - 1].surface == L"ても" || words[i - 1].surface == L"でも")) continue; // 見なくても|分かる
            if (g != D::G_AUX && g != D::G_PARTICLE && g != D::G_VERB_DEP && g != D::G_VERB_SUFFIX && g != D::G_ADJ_DEP && g != D::G_ADJ_SUFFIX && g != D::G_NOUN_SUFFIX && g != D::G_NOUN_DEP) return false;
        }
        return true;
    }

    // The model joins a verb or an adjective with endings that never follow that form of it; a name (高田, 天羽, 持田) or a compound (王子役) has the
    // same reading. verbFormStrict 16 = adjectives, 32 = the form of the verb, 64 = a suffix of one character, 128 = the end.
    bool OddForm1210(const std::vector<StatWord>& words, int strict) const {
        using D = MappedStatDict;
        const auto one = [](const std::wstring& s, std::wstring_view of) { return s.size() == 1 && of.find(s[0]) != std::wstring_view::npos; };
        const auto in = [](wchar_t c, std::wstring_view of) { return of.find(c) != std::wstring_view::npos; };
        const std::wstring& next = words[1].surface;
        const wchar_t end = words[0].surface.back();
        if (_mappedStat.GroupOf(words[0].lid) == D::G_ADJ) {
            if (strict & 16) {
                // 白い|た (白板), 高い|だ, 多い|け, 多く|さ (大草); 白い|し is good Japanese, but 白石 is no less likely
                if (in(end, L"いくっれろう")) { if (one(next, end == L'い' ? L"ただてばけし" : L"さ")) return true; }
                // 高|た (高田), 甘|ば, 怖|か: the stem goes on with さ, そう, すぎる, め, み, げ, がる only
                else if (!(one(next, L"さめみげっ") || next.compare(0, 2, L"そう") == 0 || next.compare(0, 2, L"すぎ") == 0 || next.compare(0, 2, L"過ぎ") == 0 || (next[0] == L'が' && next.size() > 1))) return true;
            }
        } else if (strict & 32) {
            if (in(end, L"うくぐすつぬぶむる") && (one(next, L"ただて") || next == L"ちゃ")) return true; // 持つ|だ, 降る|て
            if (in(end, L"んかがさたなばまらわ") && in(next[0], L"たて")) return true; // 死ん|た, 変わら|た
        }
        if (strict & 64) for (size_t i = 1; i < words.size(); ++i) // 見|部, 応じ|役, 見せ|こ; やり|方
            if (words[i].surface.size() == 1 && _mappedStat.GroupOf(words[i].lid) == D::G_NOUN_SUFFIX && !in(words[i].surface[0], L"方さめみげ")) return true;
        if (strict & 128) {
            const std::wstring& last = words.back().surface, &before = words[words.size() - 2].surface;
            const uint8_t g = _mappedStat.GroupOf(words.back().lid);
            if (one(last, L"じきけ") || (last == L"に" && one(before, L"ただ"))) return true; // 変わら|じ, 試す|け, 似|た|に
            if ((g == D::G_VERB_SUFFIX || g == D::G_VERB_DEP) && (one(last, L"れせきし") || last == L"られ" || last == L"させ")) return true; // 言わ|せ, 湧い|て|き: more has to follow
        }
        return false;
    }

    // Streaming live word-by-word conversion while user is still typing!
    // Converts all completed past words (clauses[0..n-2]) immediately and leaves the last active word as hiragana.
    bool ConvertStreamingPastWords(
        const std::wstring& readingKana,
        const std::wstring& romajiBuf,
        bool useMsImeFallback,
        std::wstring& outDisplay) {

        if (readingKana.size() < 2) return false;
        auto clauses = SegmentIntoClauses(readingKana, useMsImeFallback);
        if (clauses.size() < 2) return false;

        std::wstring convertedPast;
        for (size_t i = 0; i + 1 < clauses.size(); ++i) {
            auto cands = Convert(clauses[i], clauses[i], useMsImeFallback, false, 1, true, true, true, true, L"", i);
            if (!cands.empty()) {
                convertedPast += cands[0].text;
            } else {
                convertedPast += clauses[i];
            }
        }
        outDisplay = convertedPast + clauses.back() + romajiBuf;
        return true;
    }

    // Recursive-descent math expression evaluator (e.g. "1+2=" -> "3", "(10+20)/3=" -> "10", "2^10=" -> "1024")
    // Programmer Radix Converter & Smart Unit Converter (e.g. "0xFF="->"255", "255hex="->"0xFF", "100c="->"212°F", "10inch="->"25.4cm", "1tb="->"1024GB")
    static bool TryEvaluateUnitOrRadix(const std::wstring& rawAscii, std::wstring& outResult, std::wstring& outLabel) {
        if (rawAscii.size() < 4 || rawAscii.back() != L'=') return false;
        std::wstring body;
        body.reserve(rawAscii.size() - 1);
        for (size_t i = 0; i + 1 < rawAscii.size(); ++i) body += (wchar_t)towlower(rawAscii[i]);

        // 0. RGB <-> HEX Color Code Converter (e.g. "#FF0080="->"rgb(255, 0, 128)", "rgb(255,0,128)="->"#FF0080")
        if (body.size() == 7 && body[0] == L'#') {
            bool allHex = true;
            for (size_t i = 1; i < 7; ++i) {
                wchar_t c = body[i];
                if (!((c >= L'0' && c <= L'9') || (c >= L'a' && c <= L'f'))) { allHex = false; break; }
            }
            if (allHex) {
                unsigned long rgb = std::wcstoul(body.c_str() + 1, nullptr, 16);
                wchar_t buf[64] = {};
                wsprintfW(buf, L"rgb(%u, %u, %u)", (rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
                outResult = buf; outLabel = L"カラー変換"; return true;
            }
        }
        if (body.size() >= 10 && body.compare(0, 4, L"rgb(") == 0 && body.back() == L')') {
            unsigned int r = 0, g = 0, b = 0;
            if (swscanf_s(body.c_str(), L"rgb(%u,%u,%u)", &r, &g, &b) == 3 && r <= 255 && g <= 255 && b <= 255) {
                wchar_t buf[32] = {};
                wsprintfW(buf, L"#%02X%02X%02X", r, g, b);
                outResult = buf; outLabel = L"カラー変換"; return true;
            }
        }
        // 0.5. Quick Discount Calculator (e.g. "5000off20=" -> "4,000円 (20%OFF)")
        size_t offPos = body.find(L"off");
        if (offPos != std::wstring::npos && offPos >= 2 && offPos + 3 < body.size()) {
            wchar_t *e1 = nullptr, *e2 = nullptr;
            double price = std::wcstod(body.substr(0, offPos).c_str(), &e1);
            double pct = std::wcstod(body.substr(offPos + 3).c_str(), &e2);
            if (e1 && *e1 == L'\0' && e2 && *e2 == L'\0' && price > 0 && pct > 0 && pct < 100) {
                long long discounted = (long long)std::llround(price * (100.0 - pct) / 100.0);
                outResult = FormatWithCommas(std::to_wstring(discounted)) + L"円";
                outLabel = L"割引計算";
                return true;
            }
        }

        // 1. Hex / Bin -> Dec (e.g. 0xff=, 0b1010=)
        if (body.size() >= 3 && body[0] == L'0' && (body[1] == L'x' || body[1] == L'b')) {
            int base = (body[1] == L'x') ? 16 : 2;
            wchar_t* endp = nullptr;
            unsigned long long v = std::wcstoull(body.c_str() + 2, &endp, base);
            if (endp && *endp == L'\0') {
                outResult = std::to_wstring(v);
                outLabel = (base == 16) ? L"16進→10進" : L"2進→10進";
                return true;
            }
            return false;
        }
        // 2. Dec -> Hex / Bin (e.g. 255hex=, 42bin=)
        auto endsWith = [&](const wchar_t* suf) -> bool {
            size_t sl = wcslen(suf);
            return body.size() > sl && body.compare(body.size() - sl, sl, suf) == 0;
        };
        auto parseNum = [&](size_t sufLen, double& outVal) -> bool {
            std::wstring ns = body.substr(0, body.size() - sufLen);
            if (ns.empty()) return false;
            wchar_t* endp = nullptr;
            outVal = std::wcstod(ns.c_str(), &endp);
            return endp && *endp == L'\0' && std::isfinite(outVal);
        };
        auto fmtNum = [](double v) -> std::wstring {
            double r = std::round(v);
            if (std::fabs(v - r) < 1e-6 && std::fabs(r) < 1e15) return std::to_wstring((long long)r);
            wchar_t buf[64] = {};
            swprintf_s(buf, ARRAYSIZE(buf), L"%.6g", v);
            return buf;
        };
        if (endsWith(L"hex")) {
            double v = 0;
            if (parseNum(3, v) && v >= 0 && v < 1e15) {
                wchar_t buf[64] = {};
                swprintf_s(buf, ARRAYSIZE(buf), L"0x%llX", (unsigned long long)std::llround(v));
                outResult = buf; outLabel = L"10進→16進"; return true;
            }
        } else if (endsWith(L"bin")) {
            double v = 0;
            if (parseNum(3, v) && v >= 0 && v <= 4294967295.0) {
                unsigned long long iv = (unsigned long long)std::llround(v);
                if (iv == 0) { outResult = L"0b0"; outLabel = L"10進→2進"; return true; }
                std::wstring b;
                while (iv > 0) { b.push_back((iv & 1) ? L'1' : L'0'); iv >>= 1; }
                std::reverse(b.begin(), b.end());
                outResult = L"0b" + b; outLabel = L"10進→2進"; return true;
            }
        }
        // 3. Smart Unit Conversions (cm, km, kg, c/f temperature, inch, mile, mb/gb/tb)
        double v = 0;
        if (endsWith(L"inch") && parseNum(4, v)) { outResult = fmtNum(v * 2.54) + L"cm"; outLabel = L"単位換算"; return true; }
        if (endsWith(L"mile") && parseNum(4, v)) { outResult = fmtNum(v * 1.60934) + L"km"; outLabel = L"単位換算"; return true; }
        if (endsWith(L"cm") && parseNum(2, v)) { outResult = fmtNum(v / 100.0) + L"m"; outLabel = L"単位換算"; return true; }
        if (endsWith(L"km") && parseNum(2, v)) { outResult = fmtNum(v * 1000.0) + L"m"; outLabel = L"単位換算"; return true; }
        if (endsWith(L"kg") && parseNum(2, v)) { outResult = fmtNum(v * 1000.0) + L"g"; outLabel = L"単位換算"; return true; }
        if (endsWith(L"mb") && parseNum(2, v)) { outResult = fmtNum(v / 1024.0) + L"GB"; outLabel = L"単位換算"; return true; }
        if (endsWith(L"gb") && parseNum(2, v)) { outResult = fmtNum(v * 1024.0) + L"MB"; outLabel = L"単位換算"; return true; }
        if (endsWith(L"tb") && parseNum(2, v)) { outResult = fmtNum(v * 1024.0) + L"GB"; outLabel = L"単位換算"; return true; }
        if (endsWith(L"c") && parseNum(1, v)) { outResult = fmtNum(v * 9.0 / 5.0 + 32.0) + L"°F"; outLabel = L"温度換算"; return true; }
        if (endsWith(L"f") && parseNum(1, v)) { outResult = fmtNum((v - 32.0) * 5.0 / 9.0) + L"℃"; outLabel = L"温度換算"; return true; }
        return false;
    }

    static bool TryEvaluateMathExpr(const std::wstring& rawAscii, std::wstring& outResult) {
        if (rawAscii.size() < 4 || rawAscii.back() != L'=') return false;
        std::wstring expr = rawAscii.substr(0, rawAscii.size() - 1);
        bool hasDigitOrConst = false, hasOpOrFunc = false;
        for (wchar_t c : expr) {
            if (c >= L'0' && c <= L'9') hasDigitOrConst = true;
            else if (c == L'+' || c == L'-' || c == L'*' || c == L'/' || c == L'^' || c == L'%') hasOpOrFunc = true;
            else if ((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z')) { hasOpOrFunc = true; hasDigitOrConst = true; }
            else if (c != L'.' && c != L'(' && c != L')' && c != L' ') return false;
        }
        if (!hasDigitOrConst || !hasOpOrFunc) return false;

        struct Parser {
            const std::wstring& s;
            size_t pos = 0;
            bool ok = true;

            void skip() { while (pos < s.size() && s[pos] == L' ') ++pos; }
            double parseExpr() {
                double v = parseTerm();
                while (ok) {
                    skip();
                    if (pos < s.size() && (s[pos] == L'+' || s[pos] == L'-')) {
                        wchar_t op = s[pos++];
                        double r = parseTerm();
                        v = (op == L'+') ? (v + r) : (v - r);
                    } else break;
                }
                return v;
            }
            double parseTerm() {
                double v = parsePower();
                while (ok) {
                    skip();
                    if (pos < s.size() && (s[pos] == L'*' || s[pos] == L'/' || s[pos] == L'%')) {
                        wchar_t op = s[pos++];
                        double r = parsePower();
                        if (op == L'*') v *= r;
                        else if (op == L'/') {
                            if (std::fabs(r) < 1e-15) { ok = false; return 0.0; }
                            v /= r;
                        } else {
                            if (std::fabs(r) < 1e-15) { ok = false; return 0.0; }
                            v = std::fmod(v, r);
                        }
                    } else break;
                }
                return v;
            }
            double parsePower() {
                double base = parseUnary();
                skip();
                if (ok && pos < s.size() && s[pos] == L'^') {
                    ++pos;
                    double exp = parsePower();
                    base = std::pow(base, exp);
                }
                return base;
            }
            double parseUnary() {
                skip();
                if (pos < s.size() && s[pos] == L'+') { ++pos; return parseUnary(); }
                if (pos < s.size() && s[pos] == L'-') { ++pos; return -parseUnary(); }
                return parsePrimary();
            }
            double parsePrimary() {
                skip();
                if (pos < s.size() && s[pos] == L'(') {
                    ++pos;
                    double v = parseExpr();
                    skip();
                    if (pos < s.size() && s[pos] == L')') ++pos;
                    else ok = false;
                    return v;
                }
                // Scientific constants & functions (pi, e, sqrt, abs, sin, cos, tan, log, ln, floor, ceil, round)
                if (pos < s.size() && ((s[pos] >= L'a' && s[pos] <= L'z') || (s[pos] >= L'A' && s[pos] <= L'Z'))) {
                    size_t start = pos;
                    while (pos < s.size() && ((s[pos] >= L'a' && s[pos] <= L'z') || (s[pos] >= L'A' && s[pos] <= L'Z'))) ++pos;
                    std::wstring id;
                    for (size_t k = start; k < pos; ++k) id += (wchar_t)towlower(s[k]);
                    if (id == L"pi") return 3.14159265358979323846;
                    if (id == L"e") return 2.71828182845904523536;
                    skip();
                    if (pos >= s.size() || s[pos] != L'(') { ok = false; return 0.0; }
                    ++pos;
                    double arg = parseExpr();
                    skip();
                    if (pos < s.size() && s[pos] == L')') ++pos;
                    else { ok = false; return 0.0; }
                    if (id == L"sqrt") { if (arg < 0) { ok = false; return 0.0; } return std::sqrt(arg); }
                    if (id == L"abs") return std::fabs(arg);
                    if (id == L"sin") return std::sin(arg);
                    if (id == L"cos") return std::cos(arg);
                    if (id == L"tan") return std::tan(arg);
                    if (id == L"log") { if (arg <= 0) { ok = false; return 0.0; } return std::log10(arg); }
                    if (id == L"ln") { if (arg <= 0) { ok = false; return 0.0; } return std::log(arg); }
                    if (id == L"floor") return std::floor(arg);
                    if (id == L"ceil") return std::ceil(arg);
                    if (id == L"round") return std::round(arg);
                    ok = false;
                    return 0.0;
                }
                size_t start = pos;
                bool seenDot = false;
                while (pos < s.size() && ((s[pos] >= L'0' && s[pos] <= L'9') || (!seenDot && s[pos] == L'.'))) {
                    if (s[pos] == L'.') seenDot = true;
                    ++pos;
                }
                if (pos == start) { ok = false; return 0.0; }
                return std::wcstod(s.substr(start, pos - start).c_str(), nullptr);
            }
        };

        Parser p{ expr, 0, true };
        double val = p.parseExpr();
        p.skip();
        if (!p.ok || p.pos != expr.size() || !std::isfinite(val)) return false;

        double rounded = std::round(val);
        if (std::fabs(val - rounded) < 1e-9 && std::fabs(rounded) < 1e15) {
            long long iv = (long long)rounded;
            outResult = std::to_wstring(iv);
        } else {
            wchar_t buf[64] = {};
            swprintf_s(buf, ARRAYSIZE(buf), L"%.10g", val);
            outResult = buf;
        }
        return !outResult.empty();
    }

    // Mixed half-width digit + Japanese converter (e.g. "1がつ"->"1月", "2026ねん"->"2026年", "きょうは3じ"->"今日は3時")
    bool TryConvertMixedDigitJapanese(const std::wstring& reading, bool useMsImeFallback, std::wstring& outConverted) {
        bool hasDigit = false, hasKana = false;
        for (wchar_t c : reading) {
            if (c >= L'0' && c <= L'9') hasDigit = true;
            else if (c >= 0x3041 && c <= 0x3096) hasKana = true;
        }
        if (!hasDigit || !hasKana) return false;

        static const std::unordered_map<std::wstring, std::wstring> kCounters = {
            { L"がつ", L"月" }, { L"ねん", L"年" }, { L"にち", L"日" }, { L"じ", L"時" },
            { L"ふん", L"分" }, { L"ぷん", L"分" }, { L"びょう", L"秒" }, { L"えん", L"円" },
            { L"まんえん", L"万円" }, { L"おくえん", L"億円" }, { L"まん", L"万" }, { L"おく", L"億" },
            { L"にん", L"人" }, { L"こ", L"個" }, { L"まい", L"枚" }, { L"ほん", L"本" },
            { L"ぽん", L"本" }, { L"ぼん", L"本" }, { L"さつ", L"冊" }, { L"だい", L"台" },
            { L"かい", L"回" }, { L"ばん", L"番" }, { L"ばい", L"倍" }, { L"わり", L"割" },
            { L"さい", L"歳" }, { L"てん", L"点" }, { L"けん", L"件" }, { L"めい", L"名" },
            { L"ど", L"度" }, { L"い", L"位" }, { L"しょう", L"勝" },
            { L"ひき", L"匹" }, { L"ぴき", L"匹" }, { L"びき", L"匹" }, { L"とう", L"頭" },
            { L"はい", L"杯" }, { L"ぱい", L"杯" }, { L"はく", L"泊" }, { L"しょく", L"食" },
            { L"ちゃく", L"着" }, { L"そく", L"足" }, { L"きょく", L"曲" }, { L"かん", L"巻" },
            { L"ぎょう", L"行" }, { L"れつ", L"列" }, { L"くみ", L"組" }, { L"はこ", L"箱" },
            { L"ふくろ", L"袋" }, { L"つう", L"通" }, { L"しゃ", L"社" }, { L"てんぽ", L"店舗" },
            { L"じかん", L"時間" }, { L"しゅうかん", L"週間" }, { L"かげつ", L"ヶ月" }, { L"ねんかん", L"年間" },
            { L"きろ", L"km" }, { L"めーとる", L"m" }, { L"せんち", L"cm" }, { L"みり", L"mm" },
            { L"ぐらむ", L"g" }, { L"りっとる", L"L" }, { L"ばいと", L"バイト" },
            { L"めが", L"MB" }, { L"ぎが", L"GB" }, { L"てら", L"TB" },
            { L"もじ", L"文字" }, { L"ぺーじ", L"ページ" }, { L"ぱーせんと", L"%" }
        };

        outConverted.clear();
        size_t i = 0, n = reading.size();
        bool prevWasDigitRun = false;
        while (i < n) {
            if (reading[i] >= L'0' && reading[i] <= L'9') {
                size_t j = i;
                while (j < n && ((reading[j] >= L'0' && reading[j] <= L'9') || reading[j] == L'.' || reading[j] == L',' || reading[j] == L'-')) {
                    ++j;
                }
                outConverted += reading.substr(i, j - i);
                i = j;
                prevWasDigitRun = true;
            } else {
                size_t j = i;
                while (j < n && !(reading[j] >= L'0' && reading[j] <= L'9')) {
                    ++j;
                }
                std::wstring span = reading.substr(i, j - i);
                // If immediately after a digit run, check counter suffix first (e.g. 1+がつ -> 1月, 3+じ -> 3時)
                bool matchedCounter = false;
                if (prevWasDigitRun) {
                    auto cit = kCounters.find(span);
                    if (cit != kCounters.end()) {
                        outConverted += cit->second;
                        matchedCounter = true;
                    } else {
                        // Also check leading counter + trailing particle/clause (e.g. 3じに -> 3時に)
                        for (size_t clen = std::min((size_t)5, span.size()); clen >= 1; --clen) {
                            auto cit2 = kCounters.find(span.substr(0, clen));
                            if (cit2 != kCounters.end()) {
                                outConverted += cit2->second;
                                if (clen < span.size()) {
                                    outConverted += ConvertJpSpanSmart(span.substr(clen), useMsImeFallback);
                                }
                                matchedCounter = true;
                                break;
                            }
                        }
                    }
                }
                if (!matchedCounter) {
                    outConverted += ConvertJpSpanSmart(span, useMsImeFallback);
                }
                i = j;
                prevWasDigitRun = false;
            }
        }
        return !outConverted.empty() && outConverted != reading;
    }

    // pre.13 sim: subsidiary (auxiliary) verbs that follow a te-form are written in Hiragana
    // (～しております, ～しておいた, ～してみる, ～してくる, ～していく, ～してしまった, ～してもらう).
    static bool IsSubsidiaryVerbReading(const std::wstring& r) {
        if (r.size() < 2 || r.size() > 9) return false;
        static constexpr std::wstring_view kStems[] = {
            L"おります", L"おりまし", L"おりませ", L"おいて", L"おいた", L"おく", L"おきま", L"おこう", L"おけば",
            L"みる", L"みた", L"みて", L"みま", L"みよう", L"みれば",
            L"くる", L"くれる", L"くれた", L"くれて", L"くれま", L"くれな",
            L"きます", L"きまし", L"きた", L"きて",
            L"いく", L"いった", L"いって", L"いきま", L"いこう",
            L"あげる", L"あげた", L"あげて", L"あげま", L"もらう", L"もらっ", L"もらい", L"もらえ",
            L"しまう", L"しまった", L"しまって", L"しまいま", L"しまお",
            L"いる", L"いた", L"いて", L"います", L"いまし", L"いませ", L"ほしい", L"ほしかっ", L"いただ"
        };
        std::wstring_view v(r);
        for (auto s : kStems) {
            if (v.size() >= s.size() && v.substr(0, s.size()) == s) return true;
        }
        return false;
    }

    // Symbol / emoji / private-use character (anything that is not ASCII, kana, kanji or full-width forms).
    static bool HasSymbolChar(const std::wstring& t) {
        for (wchar_t c : t) {
            if ((c >= 0x80 && c < 0x3000) || (c >= 0xD800 && c <= 0xDFFF) || (c >= 0xE000 && c <= 0xF8FF)) return true;
        }
        return false;
    }

    // v1.2.10: can `text` be read as `reading`? Kana must stand in it as they are (Katakana as Hiragana), a run of anything
    // else takes one or more Kana.
    static bool FitsReading1210(const std::wstring& text, const std::wstring& reading) {
        const size_t n = reading.size();
        if (text.empty() || n == 0 || n > 80) return true;
        auto hira = [](wchar_t c) -> wchar_t { return (c >= 0x30A1 && c <= 0x30F6) ? (wchar_t)(c - 0x60) : c; };
        auto kana = [](wchar_t c) { return (c >= 0x3041 && c <= 0x3096) || (c >= 0x30A1 && c <= 0x30F6) || c == L'ー'; };
        std::vector<char> at(n + 1, 0), next;
        at[0] = 1;
        for (size_t i = 0; i < text.size(); ++i) {
            next.assign(n + 1, 0);
            const bool k = kana(text[i]);
            const bool small = text[i] == L'ヶ' || text[i] == L'ヵ' || text[i] == L'ゕ' || text[i] == L'ゖ';
            for (size_t p = 0; p < n; ++p) {
                if (!at[p]) continue;
                if (k && !small) { if (hira(text[i]) == reading[p]) next[p + 1] = 1; }
                else for (size_t q = p + 1; q <= n; ++q) next[q] = 1;
            }
            at.swap(next);
        }
        return at[n] != 0;
    }

    // pre.13 sim: clause-level #1 sanity pass, derived from the 1000-sentence virtual typing simulation.
    // Only reorders (or adds the plain reading); never touches user-dictionary / personal-learning #1.
    // v1.2.4: the #1 candidate follows the everyday notation: Hiragana for words whose Kanji is outside the
    // jouyou list or is usually avoided (嵌る, 繋ぐ, 捗る, 喧嘩, 一旦, 目処), no Katakana emphasis (ズレ, ハマる, マシ),
    // full okurigana for compound verbs' nouns (引っ越し, 乗り換え, 締め切り). The previous #1 stays as #2.
    // (In the 9,700 tuning sentences the left-hand spellings never occur in the expected text.)
    void ApplyNotationPrefs(const std::wstring& reading, std::vector<CandidateItem>& result) const {
        if (result.empty() || reading.empty() || !_mappedStat.IsOpen() || Tune(L"notation", 1) == 0) return;
        const CandidateItem& top = result[0];
        if (top.isUserWord || top.isAutoEnglish || top.annotation == L"学習" || top.annotation == L"連想学習") return;
        // v1.2.7 (ADDY_TUNE homo127, default all on): how the collocation table reads particles (Collocation.h).
        {
            const int h = Tune(L"homo127", 8191 & ~128);
            gCollocationOptions.topicTte = (h & 4) != 0;
            gCollocationOptions.honorific = (h & 8) != 0;
            gCollocationOptions.commaAny = (h & 16) != 0;
        }
        struct Pref { std::wstring_view from, to, readingHas; int guard; }; // guard 1 = no Kanji before, 2 = no Katakana around
        static constexpr Pref kPrefs[] = {
            {L"ズレ", L"ずれ", L"ずれ", 2}, {L"畳ん", L"たたん", L"たたん", 1}, {L"畳み", L"たたみ", L"たたみ", 1},
            {L"畳む", L"たたむ", L"たたむ", 1}, {L"畳ま", L"たたま", L"たたま", 1}, {L"畳め", L"たため", L"たため", 1},
            {L"ハマっ", L"はまっ", L"はまっ", 2}, {L"ハマり", L"はまり", L"はまり", 2}, {L"ハマる", L"はまる", L"はまる", 2},
            {L"ハマら", L"はまら", L"はまら", 2}, {L"嵌", L"はま", L"はま", 0}, {L"美味し", L"おいし", L"おいし", 0},
            {L"喧嘩", L"けんか", L"けんか", 0}, {L"一旦", L"いったん", L"いったん", 0}, {L"目処", L"めど", L"めど", 0},
            {L"途端", L"とたん", L"とたん", 0}, {L"繋", L"つな", L"つな", 0}, {L"マシ", L"まし", L"まし", 2},
            {L"嘘", L"うそ", L"うそ", 0}, {L"栞", L"しおり", L"しおり", 0}, {L"軋", L"きし", L"きし", 0},
            {L"凌", L"しの", L"しの", 0}, {L"嵩張", L"かさば", L"かさば", 0}, {L"嵩", L"かさ", L"かさ", 0}, {L"捌", L"さば", L"さば", 0},
            {L"オネエチャン", L"お姉ちゃん", L"おねえちゃん", 0},
            {L"捗", L"はかど", L"はかど", 0}, {L"痺", L"しび", L"しび", 0}, {L"賑", L"にぎ", L"にぎ", 0},
            {L"称え", L"たたえ", L"たたえ", 0}, {L"概ね", L"おおむね", L"おおむね", 0},
            {L"引越し", L"引っ越し", L"ひっこし", 0}, {L"引越", L"引っ越し", L"ひっこし", 0},
            {L"乗換え", L"乗り換え", L"のりかえ", 0}, {L"乗換", L"乗り換え", L"のりかえ", 0},
            {L"詰替え", L"詰め替え", L"つめかえ", 0}, {L"詰替", L"詰め替え", L"つめかえ", 0},
            {L"締切り", L"締め切り", L"しめきり", 0}, {L"締切", L"締め切り", L"しめきり", 0},
            {L"張替え", L"張り替え", L"はりかえ", 0}, {L"張替", L"張り替え", L"はりかえ", 0},
            {L"バッサリ", L"ばっさり", L"ばっさり", 0}, {L"ホッと", L"ほっと", L"ほっと", 0},
            {L"良かっ", L"よかっ", L"よかっ", 1}, {L"良く", L"よく", L"よく", 1}, {L"良さ", L"よさ", L"よさ", 1},
            // v1.2.5: words written with Kanji outside the jouyou list (or a jouyou Kanji with a reading outside the
            // list) are written in Kana. In the 9,000 tuning sentences of v1.2.5 the Kanji spelling never occurs
            // (溜ま 0 : たま 17, 茹 0 : ゆ 37, 綺麗 0 : きれい 18, 怪我 0 : けが 16, 嬉し 0 : うれし 18).
            // (醤油・味噌・絆創膏 are not here: the 30,000 generated sentences write them in Kanji.)
            {L"捻挫", L"ねんざ", L"ねんざ", 0}, {L"喘息", L"ぜんそく", L"ぜんそく", 0}, {L"癇癪", L"かんしゃく", L"かんしゃく", 0},
            {L"椎茸", L"しいたけ", L"しいたけ", 0}, {L"揉", L"も", L"も", 0}, {L"溜", L"た", L"た", 0}, {L"茹", L"ゆ", L"ゆ", 0},
            {L"痒", L"かゆ", L"かゆ", 0}, {L"真似", L"まね", L"まね", 0}, {L"煙草", L"たばこ", L"たばこ", 0},
            {L"惚れ", L"ぼれ", L"ぼれ", 0}, {L"惚れ", L"ほれ", L"ほれ", 0}, {L"馳走", L"ちそう", L"ちそう", 0},
            {L"裾分け", L"すそ分け", L"すそわけ", 0}, {L"骨粗鬆症", L"骨粗しょう症", L"こつそしょうしょう", 0},
            {L"爪楊枝", L"つまようじ", L"つまようじ", 0}, {L"台詞", L"せりふ", L"せりふ", 0}, {L"眩し", L"まぶし", L"まぶし", 0},
            {L"紫陽花", L"あじさい", L"あじさい", 0}, {L"提灯", L"ちょうちん", L"ちょうちん", 0}, {L"埴輪", L"はにわ", L"はにわ", 0},
            {L"神輿", L"みこし", L"みこし", 0}, {L"躾", L"しつけ", L"しつけ", 0}, {L"蒔", L"ま", L"ま", 0}, {L"撒", L"ま", L"ま", 0},
            {L"糞", L"ふん", L"ふん", 0}, {L"籾", L"もみ", L"もみ", 0}, {L"蹄", L"ひづめ", L"ひづめ", 0}, {L"鞘", L"さや", L"さや", 0},
            {L"柑橘", L"かんきつ", L"かんきつ", 0}, {L"懐く", L"なつく", L"なつく", 0}, {L"懐い", L"なつい", L"なつい", 0},
            {L"懐か", L"なつか", L"なつかな", 0}, {L"麹", L"こうじ", L"こうじ", 0}, {L"鯖", L"さば", L"さば", 0},
            {L"匂", L"にお", L"にお", 0}, {L"臭う", L"におう", L"におう", 0}, {L"臭っ", L"におっ", L"におっ", 0},
            {L"剥が", L"はが", L"はが", 0}, {L"剥く", L"むく", L"むく", 0}, {L"剥い", L"むい", L"むい", 0}, {L"剥け", L"むけ", L"むけ", 0},
            {L"鳩", L"ハト", L"はと", 0}, {L"雀", L"スズメ", L"すずめ", 0}, {L"猪", L"イノシシ", L"いのしし", 0},
            {L"蝶", L"チョウ", L"ちょう", 0}, {L"苺", L"イチゴ", L"いちご", 0}, {L"葡萄", L"ブドウ", L"ぶどう", 0},
            {L"林檎", L"リンゴ", L"りんご", 0}, {L"兎", L"ウサギ", L"うさぎ", 0}, {L"蜜柑", L"ミカン", L"みかん", 0},
            {L"人参", L"にんじん", L"にんじん", 0}, {L"南瓜", L"かぼちゃ", L"かぼちゃ", 0}, {L"生姜", L"しょうが", L"しょうが", 0},
            {L"胡椒", L"こしょう", L"こしょう", 0}, {L"茄子", L"なす", L"なす", 0}, {L"牛蒡", L"ごぼう", L"ごぼう", 0},
            {L"綺麗", L"きれい", L"きれい", 0}, {L"嬉し", L"うれし", L"うれし", 0}, {L"沢山", L"たくさん", L"たくさん", 0},
            {L"怪我", L"けが", L"けが", 0}, {L"可愛", L"かわい", L"かわい", 0}, {L"勿論", L"もちろん", L"もちろん", 0},
            {L"呟", L"つぶや", L"つぶや", 0}, {L"噂", L"うわさ", L"うわさ", 0}, {L"拘", L"こだわ", L"こだわ", 0},
            {L"凄", L"すご", L"すご", 0}, {L"揃", L"そろ", L"そろ", 0}, {L"貰", L"もら", L"もら", 0}, {L"殆ど", L"ほとんど", L"ほとんど", 0},
            {L"暫く", L"しばらく", L"しばらく", 0}, {L"流石", L"さすが", L"さすが", 0}, {L"滅茶苦茶", L"めちゃくちゃ", L"めちゃくちゃ", 0},
            {L"今更", L"今さら", L"いまさら", 0}, {L"活か", L"生か", L"いか", 1}, {L"吹替", L"吹き替え", L"ふきかえ", 0},
            {L"待受け", L"待ち受け", L"まちうけ", 0}, {L"待受", L"待ち受け", L"まちうけ", 0}, {L"塗替え", L"塗り替え", L"ぬりかえ", 0},
            {L"取扱い", L"取り扱い", L"とりあつかい", 0}, {L"取扱", L"取り扱い", L"とりあつかい", 0},
            {L"気持が", L"気持ちが", L"きもちが", 0}, {L"気持で", L"気持ちで", L"きもちで", 0}, {L"気持を", L"気持ちを", L"きもちを", 0},
            {L"気持に", L"気持ちに", L"きもちに", 0}, {L"気持は", L"気持ちは", L"きもちは", 0}, {L"気持も", L"気持ちも", L"きもちも", 0},
            {L"無し", L"なし", L"なし", 1}, {L"鰹", L"かつお", L"かつお", 0}, {L"痰", L"たん", L"たん", 0}, {L"団扇", L"うちわ", L"うちわ", 0},
            {L"随分", L"ずいぶん", L"ずいぶん", 0}, {L"追い付", L"追いつ", L"おいつ", 0}, {L"間もなく", L"まもなく", L"まもなく", 0},
            {L"ニンニク", L"にんにく", L"にんにく", 2}, {L"トロトロ", L"とろとろ", L"とろとろ", 2},
            // Mimetic words in Katakana are written in Hiragana (0 : 15 in the tuning sentences).
            {L"ドキドキ", L"どきどき", L"どきどき", 2}, {L"ボロボロ", L"ぼろぼろ", L"ぼろぼろ", 2}, {L"ジメジメ", L"じめじめ", L"じめじめ", 2},
            {L"ポカポカ", L"ぽかぽか", L"ぽかぽか", 2}, {L"チカチカ", L"ちかちか", L"ちかちか", 2}, {L"グツグツ", L"ぐつぐつ", L"ぐつぐつ", 2},
            {L"コトコト", L"ことこと", L"ことこと", 2}, {L"ヒヤッと", L"ひやっと", L"ひやっと", 2}, {L"ドキッと", L"どきっと", L"どきっと", 2},
            {L"ズバリ", L"ずばり", L"ずばり", 2}, {L"ハンコ", L"はんこ", L"はんこ", 2}, {L"セリフ", L"せりふ", L"せりふ", 2},
            {L"ヒヤヒヤ", L"ひやひや", L"ひやひや", 2}, {L"ハラハラ", L"はらはら", L"はらはら", 2}, {L"ウトウト", L"うとうと", L"うとうと", 2},
            // Hiragana 何 words the model leaves in Kana (何の 3 : なんの 0, 何か 11 : なにか 0).
            {L"なんの", L"何の", L"なんの", 3}, {L"なにか", L"何か", L"なにか", 3},
            // v1.2.6 (from 辛 on; ADDY_TUNE notation126=0 turns them off): Kanji outside the jouyou list, readings
            // outside it, standard okurigana and the everyday Kana words. guard 4 = no Kanji after, 5 = Kanji after.
            {L"辛", L"つら", L"つら", 1}, {L"ハサミ", L"はさみ", L"はさみ", 2}, {L"予め", L"あらかじめ", L"あらかじめ", 0},
            {L"折角", L"せっかく", L"せっかく", 0},
            {L"ただ今", L"ただいま", L"ただいま", 0}, {L"只今", L"ただいま", L"ただいま", 0}, {L"御足労", L"ご足労", L"ごそくろう", 0},
            {L"お陰様", L"おかげさま", L"おかげさま", 0}, {L"お陰", L"おかげ", L"おかげ", 0}, {L"控え目", L"控えめ", L"ひかえめ", 0}, {L"少な目", L"少なめ", L"すくなめ", 0},
            {L"多目", L"多め", L"おおめ", 0}, {L"涼し気", L"涼しげ", L"すずしげ", 0}, {L"悲し気", L"悲しげ", L"かなしげ", 0},
            {L"向っ", L"向かっ", L"むかっ", 0}, {L"向わ", L"向かわ", L"むかわ", 0}, {L"話始", L"話し始", L"はなしはじ", 0},
            {L"思いの外", L"思いのほか", L"おもいのほか", 0}, {L"お替り", L"おかわり", L"おかわり", 0}, {L"お代わり", L"おかわり", L"おかわり", 0},
            {L"詰将棋", L"詰め将棋", L"つめしょうぎ", 0}, {L"茶碗", L"茶わん", L"ちゃわん", 0}, {L"濡", L"ぬ", L"ぬ", 0},
            {L"ヶ所", L"か所", L"かしょ", 0}, {L"カ所", L"か所", L"かしょ", 0}, {L"ヵ所", L"か所", L"かしょ", 0},
            {L"真っ直ぐ", L"まっすぐ", L"まっすぐ", 0}, {L"真っすぐ", L"まっすぐ", L"まっすぐ", 0},
            {L"癒さ", L"癒やさ", L"いやさ", 0}, {L"癒し", L"癒やし", L"いやし", 0}, {L"癒す", L"癒やす", L"いやす", 0},
            {L"被っ", L"かぶっ", L"かぶっ", 0}, {L"被る", L"かぶる", L"かぶる", 0}, {L"被ら", L"かぶら", L"かぶら", 0},
            {L"止ん", L"やん", L"やん", 0}, {L"止む", L"やむ", L"やむ", 0}, {L"止ま", L"やま", L"やま", 0},
            {L"大匙", L"大さじ", L"おおさじ", 0}, {L"小匙", L"小さじ", L"こさじ", 0}, {L"飴", L"あめ", L"あめ", 0},
            {L"兜", L"かぶと", L"かぶと", 0}, {L"藁", L"わら", L"わら", 0}, {L"奢", L"おご", L"おご", 0}, {L"湯煎", L"湯せん", L"ゆせん", 0},
            {L"ぼた餅", L"ぼたもち", L"ぼたもち", 0}, {L"流鏑馬", L"やぶさめ", L"やぶさめ", 0}, {L"擦りむ", L"すりむ", L"すりむ", 0},
            {L"イライラ", L"いらいら", L"いらいら", 2}, {L"ベタつ", L"べたつ", L"べたつ", 2}, {L"コショウ", L"こしょう", L"こしょう", 2},
            {L"ニオイ", L"におい", L"におい", 2}, {L"トン汁", L"豚汁", L"とんじる", 0},
            {L"取次ぎ", L"取り次ぎ", L"とりつぎ", 0},
            {L"お支払", L"お支払い", L"おしはらい", 5}, {L"寝付き", L"寝つき", L"ねつき", 0},
            {L"喋", L"しゃべ", L"しゃべ", 0}, {L"失く", L"なく", L"なく", 0}, {L"埃", L"ぼこり", L"ぼこり", 0}, {L"埃", L"ほこり", L"ほこり", 0},
            {L"凹", L"へこ", L"へこ", 0}, {L"日向ぼっこ", L"日なたぼっこ", L"ひなたぼっこ", 0}, {L"煽", L"あお", L"あお", 0},
            {L"蛹", L"さなぎ", L"さなぎ", 0}, {L"女将", L"おかみ", L"おかみ", 0}, {L"大晦日", L"大みそか", L"おおみそか", 0},
            {L"密か", L"ひそか", L"ひそか", 0}, {L"お家", L"おうち", L"おうち", 0}, {L"柚子", L"ゆず", L"ゆず", 0},
            {L"騙る", L"かたる", L"かたる", 0}, {L"騙っ", L"かたっ", L"かたっ", 0}, {L"騙ら", L"かたら", L"かたら", 0}, {L"騙り", L"かたり", L"かたり", 0},
            {L"馴染", L"なじ", L"なじ", 0}, {L"梯子", L"はしご", L"はしご", 0}, {L"石鹸", L"石けん", L"せっけん", 0},
            {L"温め", L"ぬるめ", L"ぬるめ", 0},
            {L"錆び", L"さび", L"さび", 0}, {L"錆", L"さび", L"さび", 0},
            {L"壺", L"つぼ", L"つぼ", 0}, {L"壷", L"つぼ", L"つぼ", 0}, {L"瓦礫", L"がれき", L"がれき", 0}, {L"河童", L"かっぱ", L"かっぱ", 0},
            {L"焼き立て", L"焼きたて", L"やきたて", 0}, {L"炊き立て", L"炊きたて", L"たきたて", 0},
            {L"お話でき", L"お話しでき", L"おはなしでき", 0}, {L"お話して", L"お話しして", L"おはなしして", 0},
            {L"ギリギリ", L"ぎりぎり", L"ぎりぎり", 2}, {L"フラフラ", L"ふらふら", L"ふらふら", 2}, {L"ヒヤリ", L"ひやり", L"ひやり", 2},
            {L"ピカピカ", L"ぴかぴか", L"ぴかぴか", 2}, {L"シャキッと", L"しゃきっと", L"しゃきっと", 2}, {L"サラッと", L"さらっと", L"さらっと", 2},
            {L"サクサク", L"さくさく", L"さくさく", 2}, {L"タスキ", L"たすき", L"たすき", 2}, {L"デンプン", L"でんぷん", L"でんぷん", 2},
            {L"ダイフク", L"大福", L"だいふく", 2}};
        auto isKanjiCh = [](wchar_t c) { return (c >= 0x4E00 && c <= 0x9FFF) || c == L'々'; };
        auto isKataCh = [](wchar_t c) { return c >= 0x30A1 && c <= 0x30FC; };
        auto isHiraCh = [](wchar_t c) { return c >= 0x3041 && c <= 0x3096; };
        std::wstring t = top.text;
        bool changed = false;
        // The v1.2.5 rows start at 捻挫 (ADDY_TUNE notation125=0 turns them off for measuring).
        static const size_t kFirst125 = [] {
            size_t k = 0;
            while (k < std::size(kPrefs) && kPrefs[k].from != L"捻挫") ++k;
            return k;
        }();
        const bool use125 = Tune(L"notation125", 1) != 0;
        static const size_t kFirst126 = [] {
            size_t k = 0;
            while (k < std::size(kPrefs) && kPrefs[k].from != L"辛") ++k;
            return k;
        }();
        const bool use126 = Tune(L"notation126", 1) != 0;
        // v1.2.10 (curated1210 bit 32): a verb stem needs its okurigana (蒔絵, 溜池 keep their Kanji), place names, set words and
        // words the row was not meant for stay (濡れ衣, 麹町, 不躾, 胡蝶蘭), and the result must still read as typed.
        const bool strict = CuratedOn(32);
        auto refuse = [&](const std::wstring& s, size_t pos, std::wstring_view from) {
            static constexpr std::wstring_view kStem[] = {L"嵌", L"繋", L"軋", L"凌", L"捌", L"捗", L"痺", L"賑", L"揉", L"溜", L"茹", L"痒", L"蒔", L"撒",
                                                          L"匂", L"呟", L"拘", L"揃", L"貰", L"濡", L"喋", L"凹", L"煽", L"奢", L"馴染"};
            const size_t end = pos + from.size();
            const wchar_t nx = end < s.size() ? s[end] : 0, pv = pos > 0 ? s[pos - 1] : 0;
            for (const auto& x : kStem) if (from == x && !isHiraCh(nx)) return true;
            if (from == L"濡" && s.compare(end, 2, L"れ衣") == 0) return true;
            if ((from == L"麹" || from == L"兜") && nx == L'町') return true;
            if (from == L"鯖" && nx == L'江') return true;
            if (from == L"躾" && pv == L'不') return true;
            if (from == L"蝶" && (isKanjiCh(pv) || isKanjiCh(nx) || isKataCh(pv) || isKataCh(nx))) return true;
            return false;
        };
        if (strict && reading.find(L"ほれぼれ") != std::wstring::npos) {
            const size_t q = t.find(L"惚れ惚れ");
            if (q != std::wstring::npos) { t.replace(q, 4, L"ほれぼれ"); changed = true; }
        }
        if (strict && reading.find(L"なじみ") != std::wstring::npos) {
            for (size_t q = t.find(L"馴染"); q != std::wstring::npos; q = t.find(L"馴染", q + 2)) {
                if (q + 2 < t.size() && std::wstring_view(L"みまむめもん").find(t[q + 2]) != std::wstring_view::npos) continue;
                t.replace(q, 2, L"なじみ"); // 幼馴染, 昔馴染 without the okurigana
                changed = true;
            }
        }
        for (size_t pi = 0; pi < std::size(kPrefs); ++pi) {
            const Pref& p = kPrefs[pi];
            if (!use125 && pi >= kFirst125) break;
            if (!use126 && pi >= kFirst126) break;
            if (reading.find(p.readingHas) == std::wstring::npos) continue;
            const std::wstring beforeRow = strict ? t : std::wstring();
            for (size_t pos = t.find(p.from); pos != std::wstring::npos; pos = t.find(p.from, pos + p.to.size())) {
                const size_t end = pos + p.from.size();
                if (p.guard == 4 && end < t.size() && isKanjiCh(t[end])) continue;
                if (p.guard == 5 && !(end < t.size() && isKanjiCh(t[end]))) continue;
                if (p.guard == 1 && pos > 0 && isKanjiCh(t[pos - 1])) continue;
                if (p.guard == 3 && pos > 0 && isHiraCh(t[pos - 1])) continue;
                if (p.guard == 2 && ((pos > 0 && isKataCh(t[pos - 1])) || (end < t.size() && isKataCh(t[end])))) continue;
                if (strict && refuse(t, pos, p.from)) continue;
                t.replace(pos, p.from.size(), p.to);
                changed = true;
            }
            if (strict && t != beforeRow && !FitsReading1210(t, reading) && FitsReading1210(beforeRow, reading)) t = beforeRow;
        }
        if (!changed || t == top.text) return;
        for (size_t k = 1; k < result.size(); ++k) {
            if (result[k].text != t) continue;
            CandidateItem it = std::move(result[k]);
            result.erase(result.begin() + (std::ptrdiff_t)k);
            result.insert(result.begin(), std::move(it));
            return;
        }
        result.insert(result.begin(), CandidateItem{ t, L"表記", false, false, false, false });
    }

    // v1.3.2 (Keep132.h): `was` = the text of the #1 candidate before notation passes. The words of Keep132.inc they wrote in Kana get
    // their Kanji back. `kana` = the text with the Kana spelling (unchanged when nothing was given back).
    void KeepKanji132(const std::wstring& was, std::vector<CandidateItem>& result, std::wstring& kana) const {
        if (was.empty() || result.empty() || result[0].text == was || Tune(L"keepKanji132", 1) == 0) return;
        std::wstring t;
        if (!AddyKeep::Undo(was, result[0].text, t) || t == result[0].text) return;
        kana = result[0].text;
        for (size_t k = 1; k < result.size(); ++k) {
            if (result[k].text != t) continue;
            CandidateItem it = std::move(result[k]);
            result.erase(result.begin() + (std::ptrdiff_t)k);
            result.insert(result.begin(), std::move(it));
            return;
        }
        result.insert(result.begin(), CandidateItem{ t, L"表記", false, false, false, false });
    }

    // `text` with the words of Keep132.inc in Kana, as far as the reading allows it.
    static std::wstring InKana132(const std::wstring& reading, std::wstring text) {
        for (const auto& p : AddyKeep::kPairs)
            for (size_t at = text.find(p.kanji); at != std::wstring::npos; at = text.find(p.kanji, at + 1)) {
                std::wstring t = text;
                t.replace(at, p.kanji.size(), p.kana);
                if (AddyLearn::KanaFit(reading, t)) text = std::move(t);
            }
        return text;
    }

    // The Kana spelling is the second candidate, behind the user's own ones (FillList1210 puts the reading itself far down).
    void KanaSecond132(const std::wstring& kana, std::vector<CandidateItem>& result) const {
        if (kana.empty() || result.empty() || result[0].text == kana) return;
        size_t at = 1;
        while (at < result.size() && result[at].text != kana && (result[at].isUserWord || (result[at].isLearned && result[at].annotation != L"事前学習"))) ++at;
        size_t k = at;
        while (k < result.size() && result[k].text != kana) ++k;
        if (k == result.size()) result.insert(result.begin() + (std::ptrdiff_t)at, CandidateItem{ kana, L"表記", false, false, false, false });
        else std::rotate(result.begin() + (std::ptrdiff_t)at, result.begin() + (std::ptrdiff_t)k, result.begin() + (std::ptrdiff_t)k + 1);
    }

    // v1.3.3 (ADDY_TUNE keepAlone133, 0 = off): a noun of Keep132.inc typed alone (けんか, ふたを, たんすの) never had its Kanji in the
    // ranker's list, so KeepKanji132 could not give it back and the Kana spelling stood first. Only when the clause is the whole input
    // and what follows the noun is nothing, a particle or the copula (kTail133): when the list has the Kanji spelling of exactly that
    // text, it goes first and the Kana second (KanaSecond132). Inside a sentence the ranker decides, as in v1.3.2 (しており is not
    // 檻, かもしれない not 鴨, やります not 槍). The user's own words and choices stay.
    static constexpr AddyKeep::Pair kAlone133[] = {
#include "KeepAlone133.inc"
    };
    static constexpr const wchar_t* kTail133[] = { L"", L"を", L"が", L"の", L"に", L"は", L"も", L"と", L"で", L"へ", L"や", L"から", L"まで",
        L"より", L"だ", L"です", L"だった", L"でした", L"とか", L"など", L"には", L"では", L"とは", L"にも", L"でも", L"との", L"への", L"からの",
        L"までの" };
    bool KeepAlone133(const std::wstring& reading, const std::wstring& prevContext, std::vector<CandidateItem>& result, std::wstring& kana,
                      std::wstring& kept) const {
        if (result.empty() || Tune(L"keepAlone133", 1) == 0) return false;
        if (result[0].isUserWord || (result[0].isLearned && result[0].annotation != L"事前学習")) return false;
        if (!_clauseHints.empty() && GetTickCount64() - _clauseHintsTick < 120000) {
            if (_clauseList.size() != 1 || _clauseList[0] != reading) return false; // one clause of a longer input
        } else if (!prevContext.empty()) return false;
        const std::wstring t = result[0].text;
        size_t best = result.size();
        for (const auto& p : kAlone133) {
            const std::wstring hira(p.kana), kata = RomajiConverter::HiraganaToKatakana(hira); // (カメ, キツネ: Katakana is Kana too)
            const std::wstring* head = t.compare(0, hira.size(), hira) == 0 ? &hira : t.compare(0, kata.size(), kata) == 0 ? &kata : nullptr;
            if (!head || t.size() < head->size()) continue;
            const std::wstring rest = t.substr(head->size());
            bool tail = false;
            for (const wchar_t* x : kTail133) if (rest == x) { tail = true; break; }
            if (!tail) continue;
            const std::wstring want = std::wstring(p.kanji) + rest;
            for (size_t k = 1; k < best; ++k) if (result[k].text == want) { best = k; break; } // (of two Kanji, the one the list puts first)
        }
        if (best >= result.size()) return false;
        CandidateItem it = std::move(result[best]);
        result.erase(result.begin() + (std::ptrdiff_t)best);
        result.insert(result.begin(), std::move(it));
        kana = t; kept = result[0].text;
        return true;
    }

    // v1.2.7: notation of the #1 candidate decided by the kana around a word, not by the word itself
    // (ADDY_TUNE nota127=0 turns it off). The text before the clause (prevContext) counts as the left side,
    // so a rule also works when the clause boundary falls right before the word.
    //   1. Noun + 無し (without): 予約無しで -> 予約なしで, 休憩無しで -> 休憩なしで. Lexicalised words keep the
    //      Kanji (台無し, 名無し, 能無し, 根無し, 底無し, 一文無し).
    //   2. 要る (need) after が／は／も／か: 同意が要る -> 同意がいる, 勇気が要った -> 勇気がいった.
    //   3. Quotative と + 見られる／見ている／見ており (presumption, news style): 原因と見られる -> 原因とみられる,
    //      なると見ている -> なるとみている. Not after っと／ふと (ずっと見ていた, ちょっと見て).
    void ApplyNotationGrammar127(const std::wstring& reading, const std::wstring& prevContext,
                                 std::vector<CandidateItem>& result) const {
        if (result.empty() || reading.empty() || !_mappedStat.IsOpen() || Tune(L"nota127", 1) == 0) return;
        const CandidateItem& top = result[0];
        if (top.isUserWord || top.isAutoEnglish || top.annotation == L"学習" || top.annotation == L"連想学習") return;
        auto isKanjiCh = [](wchar_t c) { return (c >= 0x4E00 && c <= 0x9FFF) || c == L'々'; };
        std::wstring t = top.text;
        if (t.find(L'無') == std::wstring::npos && t.find(L'要') == std::wstring::npos && t.find(L'見') == std::wstring::npos) return;
        // Character before position pos of t, looking into the previous clauses when pos == 0.
        auto before = [&](const std::wstring& s, size_t pos, size_t back) -> wchar_t {
            if (pos >= back) return s[pos - back];
            const size_t k = back - pos;
            return prevContext.size() >= k ? prevContext[prevContext.size() - k] : 0;
        };
        bool changed = false;
        // 1. 無し
        if (Tune(L"nota127n", 1) && reading.find(L"なし") != std::wstring::npos) {
            for (size_t pos = t.find(L"無し"); pos != std::wstring::npos; pos = t.find(L"無し", pos + 1)) {
                const wchar_t b1 = before(t, pos, 1);
                if (!isKanjiCh(b1) || std::wstring_view(L"台名能根底文").find(b1) != std::wstring_view::npos) continue;
                t.replace(pos, 2, L"なし");
                changed = true;
            }
        }
        // 2. 要る
        if (Tune(L"nota127i", 1) && reading.find(L'い') != std::wstring::npos) {
            for (size_t pos = t.find(L'要'); pos != std::wstring::npos; pos = t.find(L'要', pos + 1)) {
                if (pos + 1 >= t.size() || std::wstring_view(L"るりっられ").find(t[pos + 1]) == std::wstring_view::npos) continue;
                const wchar_t b1 = before(t, pos, 1);
                if (std::wstring_view(L"がはもか").find(b1) == std::wstring_view::npos || b1 == 0) continue;
                t[pos] = L'い';
                changed = true;
            }
        }
        // 3. と見られる
        if (Tune(L"nota127m", 1) && reading.find(L'み') != std::wstring::npos) {
            for (size_t pos = t.find(L'見'); pos != std::wstring::npos; pos = t.find(L'見', pos + 1)) {
                const std::wstring_view rest = std::wstring_view(t).substr(pos + 1);
                const bool passive = rest.substr(0, 2) == L"られ";
                const bool watching = rest.substr(0, 2) == L"てい" || rest.substr(0, 2) == L"てお";
                if (!passive && !watching) continue;
                if (before(t, pos, 1) != L'と') continue;
                const wchar_t b2 = before(t, pos, 2);
                // plain-form ending before と (なると見ている); a noun before と only with 見られる (原因と見られる)
                const bool plainEnd = b2 && std::wstring_view(L"るただい").find(b2) != std::wstring_view::npos;
                const bool nounEnd = isKanjiCh(b2) && b2 != L'度';
                if (!(plainEnd || (passive && nounEnd))) continue;
                t[pos] = L'み';
                changed = true;
            }
        }
        if (!changed || t == top.text) return;
        for (size_t k = 1; k < result.size(); ++k) {
            if (result[k].text != t) continue;
            CandidateItem it = std::move(result[k]);
            result.erase(result.begin() + (std::ptrdiff_t)k);
            result.insert(result.begin(), std::move(it));
            return;
        }
        result.insert(result.begin(), CandidateItem{ t, L"表記", false, false, false, false });
    }

    // v1.2.8: notation of the #1 candidate as the hand-written expected texts of several sets write it (their rule is
    // "常用漢字と標準の送りがな"; ADDY_TUNE nota128 is a sum of bits, bit 1 is in ArbitrateMsWithStat). The text before
    // the clause (prevContext) counts as the left side, so a rule also works at a clause boundary.
    //   2. (verb stem | noun) + に + いく-forms is the verb 行く (purpose / destination): 撮りにいく -> 撮りに行く,
    //      病院にいけない -> 病院に行けない. いっ- forms only after a verb stem (母にいった may be 言った).
    //   4. Noun + 通り read どおり (as planned) is written どおり: 予想通り -> 予想どおり, 例年通り -> 例年どおり. Not the
    //      street words (大通り, 人通り, 裏通り ...) nor before を／が／は／沿い／から／まで (中央通りを).
    //   8. Words (ADDY_TUNE nota128w: a bit per row): 醤油 -> しょうゆ, 蓋 -> ふた, タンパク -> たんぱく, シミ -> 染み,
    //      摂る -> 取る (摂 has no kun reading in the jouyou table), ぐち -> 愚痴.
    void ApplyNotation128(const std::wstring& reading, const std::wstring& prevContext,
                          std::vector<CandidateItem>& result) const {
        if (result.empty() || reading.empty() || !_mappedStat.IsOpen()) return;
        const int bits = Tune(L"nota128", 0x7fffffff);
        if ((bits & 14) == 0) return;
        const CandidateItem& top = result[0];
        if (top.isUserWord || top.isAutoEnglish || top.annotation == L"学習" || top.annotation == L"連想学習") return;
        auto isKanjiCh = [](wchar_t c) { return (c >= 0x4E00 && c <= 0x9FFF) || c == L'々'; };
        auto isHiraCh = [](wchar_t c) { return c >= 0x3041 && c <= 0x3096; };
        auto isKataCh = [](wchar_t c) { return c >= 0x30A1 && c <= 0x30FC; };
        std::wstring t = top.text;
        // Character before position pos of t, looking into the previous clauses when pos is near 0.
        auto before = [&](size_t pos, size_t back) -> wchar_t {
            if (pos >= back) return t[pos - back];
            const size_t k = back - pos;
            return prevContext.size() >= k ? prevContext[prevContext.size() - k] : 0;
        };
        auto beforeIs = [&](size_t pos, std::wstring_view s) {
            for (size_t i = 0; i < s.size(); ++i) if (before(pos, s.size() - i) != s[i]) return false;
            return true;
        };
        bool changed = false;
        // 2. に + いく-forms
        if ((bits & 2) && reading.find(L"に") != std::wstring::npos) {
            static constexpr std::wstring_view kStemRow = L"いきしちにひみりぎじびぴえけせてねへめれげぜでべぺ";
            for (size_t pos = 0; pos + 2 <= t.size(); ++pos) {
                if (t[pos] != L'い' || before(pos, 1) != L'に') continue;
                const wchar_t c1 = t[pos + 1];
                const std::wstring_view rest = std::wstring_view(t).substr(pos + 2);
                auto r1 = [&](std::wstring_view set) { return !rest.empty() && set.find(rest[0]) != std::wstring_view::npos; };
                auto r2 = [&](std::wstring_view s) { return rest.substr(0, s.size()) == s; };
                bool form = false;
                if (c1 == L'く') form = rest.empty() || !r1(L"らつぶたえせじ");
                else if (c1 == L'き') form = r1(L"まそ") || r2(L"たい") || r2(L"たく") || r2(L"たか") || r2(L"なが");
                else if (c1 == L'か') form = r2(L"ない") || r2(L"なか") || r2(L"なき") || r2(L"なく") || r2(L"なけ") || r1(L"せれずさ");
                else if (c1 == L'け') form = r2(L"ない") || r2(L"なか") || r2(L"なく") || r2(L"ます") || r2(L"ませ") || r2(L"まし") || r1(L"るたば");
                else if (c1 == L'こ') form = r1(L"う");
                else if (c1 == L'っ') form = r1(L"たてち");
                if (!form) continue;
                const wchar_t b2 = before(pos, 2);
                const bool stem = isHiraCh(b2) && kStemRow.find(b2) != std::wstring_view::npos;
                const bool noun = isKanjiCh(b2) || isKataCh(b2);
                if (!(stem || (noun && c1 != L'っ'))) continue;
                t[pos] = L'行';
                changed = true;
            }
        }
        // 4. 〜どおり
        if ((bits & 4) && reading.find(L"どおり") != std::wstring::npos) {
            static constexpr std::wstring_view kStreet[] = {L"大", L"人", L"裏", L"表", L"本", L"中", L"横", L"目抜き", L"並木", L"駅前", L"素"}; // (素通り: a word of its own)
            for (size_t pos = t.find(L"通り"); pos != std::wstring::npos; pos = t.find(L"通り", pos + 1)) {
                if (!isKanjiCh(before(pos, 1))) continue;
                bool street = false;
                for (auto s : kStreet) if (beforeIs(pos, s)) { street = true; break; }
                const std::wstring_view after = std::wstring_view(t).substr(pos + 2);
                if (!after.empty() && (std::wstring_view(L"をがはへ沿").find(after[0]) != std::wstring_view::npos ||
                                       after.substr(0, 2) == L"から" || after.substr(0, 2) == L"まで")) street = true;
                if (street) continue;
                t.replace(pos, 2, L"どおり");
                changed = true;
            }
        }
        // 8. words
        if (bits & 8) {
            // guard 2 = no Katakana next to it; 3 = not inside a Hiragana word (no Hiragana before it in the clause, no
            // small kana or a repetition after it); 4 = only with Okurigana after it; 5 = no Kanji after it
            struct Row { std::wstring_view from, to, readingHas; int guard; };
            static constexpr Row kRows[] = {
                {L"醤油", L"しょうゆ", L"しょうゆ", 0}, {L"蓋", L"ふた", L"ふた", 5},
                {L"タンパク", L"たんぱく", L"たんぱく", 2}, {L"シミ", L"染み", L"しみ", 2},
                {L"摂", L"取", L"と", 4}, {L"ぐち", L"愚痴", L"ぐち", 3}};
            const int rowMask = Tune(L"nota128w", 0x7fffffff);
            for (const Row& p : kRows) {
                if (!(rowMask & (1 << (&p - kRows)))) continue;
                if (reading.find(p.readingHas) == std::wstring::npos) continue;
                size_t pos = t.find(p.from);
                while (pos != std::wstring::npos) {
                    const size_t end = pos + p.from.size();
                    const wchar_t nx = end < t.size() ? t[end] : 0;
                    bool skip = false;
                    if (p.guard == 2) skip = isKataCh(before(pos, 1)) || isKataCh(nx);
                    else if (p.guard == 3) skip = (pos > 0 && isHiraCh(t[pos - 1])) || (nx && std::wstring_view(L"ゃゅょ").find(nx) != std::wstring_view::npos) ||
                                                  std::wstring_view(t).substr(end, p.from.size()) == p.from;
                    else if (p.guard == 4) skip = !nx || std::wstring_view(L"るりらっれろ").find(nx) == std::wstring_view::npos;
                    else if (p.guard == 5) skip = isKanjiCh(nx);
                    if (skip) { pos = t.find(p.from, pos + 1); continue; }
                    t.replace(pos, p.from.size(), p.to);
                    changed = true;
                    pos = t.find(p.from, pos + p.to.size());
                }
            }
        }
        if (!changed || t == top.text) return;
        for (size_t k = 1; k < result.size(); ++k) {
            if (result[k].text != t) continue;
            CandidateItem it = std::move(result[k]);
            result.erase(result.begin() + (std::ptrdiff_t)k);
            result.insert(result.begin(), std::move(it));
            return;
        }
        result.insert(result.begin(), CandidateItem{ t, L"表記", false, false, false, false });
    }

    // v1.2.8 wave 2 (ADDY_TUNE nota128b, a sum of bits; 0 = as before): notation conventions that the hand-written
    // expected texts of two or more sets follow with no (or almost no) counter-example in any tuning set. Their guide
    // says "常用漢字と標準の送りがな".
    //   1. A verb-compound noun standing alone takes the standard okurigana (送り仮名の付け方 通則6 本則):
    //      申込 -> 申し込み, 振込 -> 振り込み, 届出 -> 届け出, 手続 -> 手続き. Only before a particle, punctuation or
    //      the clause end; inside a longer compound the short form stays (申込書, 振込先, 見積書). The words that keep
    //      the short form by custom (通則7: 受付, 振替, 書留, 割引, 売上, 取引, 番組 ...) are not in the table.
    //   2. お話 + する／ください is the humble verb お話しする: お話した -> お話しした, お話ください -> お話しください.
    //   4. 他 read ほか is written ほか: 他に -> ほかに, 他の -> ほかの (他社, 自他, その他 read そのた stay).
    //   8. Words: ハガキ／葉書 -> はがき, 溢れる -> あふれる, お詫び -> おわび, ご存知 -> ご存じ, お身体 -> お体,
    //      クタクタ -> くたくた, バカ -> ばか, ダンシャリ -> 断捨離, 生物 (なまもの) -> 生もの, 食べ切る -> 食べきる,
    //      みなさん -> 皆さん, もたせる -> 持たせる, 流行る -> はやる, 兄弟喧嘩 -> 兄弟げんか (the けんか row of
    //      ApplyNotationPrefs misses the voiced reading), 胡麻 -> ごま, 出汁 -> だし, 蕎麦 -> そば, タバコ -> たばこ,
    //      レイド -> 零度, 些細 -> ささい, たいへん -> 大変 (written 大変 192 times, たいへん never).
    //  16. Words in a context: 手洗い当該 -> 手洗いとうがい, 税金高杉 -> 税金高すぎ (not 高杉さん),
    //      所得を下に -> 所得をもとに, 課題として…が上げられる -> が挙げられる (present tense only: 賃金が上げられた
    //      stays).
    void ApplyNotation128b(const std::wstring& reading, const std::wstring& prevContext,
                           std::vector<CandidateItem>& result) const {
        if (result.empty() || reading.empty() || !_mappedStat.IsOpen()) return;
        const int bits = Tune(L"nota128b", 0x7fffffff);
        if ((bits & 31) == 0) return;
        const CandidateItem& top = result[0];
        if (top.isUserWord || top.isAutoEnglish || top.annotation == L"学習" || top.annotation == L"連想学習") return;
        auto isKanjiCh = [](wchar_t c) { return (c >= 0x4E00 && c <= 0x9FFF) || c == L'々'; };
        auto isKataCh = [](wchar_t c) { return c >= 0x30A1 && c <= 0x30FC; };
        std::wstring t = top.text;
        // Character before position pos of t, looking into the previous clauses at pos == 0.
        auto before = [&](size_t pos) -> wchar_t {
            if (pos >= 1) return t[pos - 1];
            return prevContext.empty() ? 0 : prevContext.back();
        };
        // At the clause end a word may go on in the next clause (ふりこみ|きじつ = 振込期日): the first character of
        // the next clause's sentence-level hint (0 when unknown or this is the last clause).
        auto nextFirst = [&]() -> wchar_t {
            const bool hintsLive = !_clauseHints.empty() && GetTickCount64() - _clauseHintsTick < 120000;
            if (_clauseList.empty() || !hintsLive) return 0;
            for (size_t k = 0; k < _clauseList.size(); ++k) {
                if (!ThisClause134(k, reading)) continue;
                if (k + 1 >= _clauseList.size()) return 0;
                if (const auto* h = HintAt134(k + 1); h && !h->empty()) return (*h)[0];
                return 0;
            }
            return 0;
        };
        bool changed = false;
        // 1. okurigana of verb-compound nouns
        if (bits & 1) {
            struct Okuri { std::wstring_view from, to, readingHas; };
            static constexpr Okuri kOkuri[] = {
                {L"申込み", L"申し込み", L"もうしこみ"}, {L"申込", L"申し込み", L"もうしこみ"},
                {L"振込み", L"振り込み", L"ふりこみ"}, {L"振込", L"振り込み", L"ふりこみ"},
                {L"払込み", L"払い込み", L"はらいこみ"}, {L"払込", L"払い込み", L"はらいこみ"},
                {L"届出", L"届け出", L"とどけで"}, {L"組換え", L"組み換え", L"くみかえ"}, {L"組換", L"組み換え", L"くみかえ"},
                {L"税込", L"税込み", L"ぜいこみ"}, {L"税抜", L"税抜き", L"ぜいぬき"}, {L"手続", L"手続き", L"てつづき"},
                {L"支払", L"支払い", L"しはらい"}, {L"受取", L"受け取り", L"うけとり"},
                {L"取付け", L"取り付け", L"とりつけ"}, {L"取付", L"取り付け", L"とりつけ"},
                {L"引落し", L"引き落とし", L"ひきおとし"}, {L"引落", L"引き落とし", L"ひきおとし"},
                {L"払戻し", L"払い戻し", L"はらいもどし"}, {L"払戻", L"払い戻し", L"はらいもどし"},
                {L"呼出し", L"呼び出し", L"よびだし"}, {L"呼出", L"呼び出し", L"よびだし"},
                {L"問合わせ", L"問い合わせ", L"といあわせ"}, {L"問合せ", L"問い合わせ", L"といあわせ"},
                {L"打合わせ", L"打ち合わせ", L"うちあわせ"}, {L"打合せ", L"打ち合わせ", L"うちあわせ"},
                {L"貸出し", L"貸し出し", L"かしだし"}, {L"貸出", L"貸し出し", L"かしだし"},
                {L"引継ぎ", L"引き継ぎ", L"ひきつぎ"}, {L"引継", L"引き継ぎ", L"ひきつぎ"},
                {L"取消し", L"取り消し", L"とりけし"}, {L"取消", L"取り消し", L"とりけし"},
                {L"切替え", L"切り替え", L"きりかえ"}, {L"切替", L"切り替え", L"きりかえ"},
                {L"売切れ", L"売り切れ", L"うりきれ"}, {L"見込", L"見込み", L"みこみ"}, {L"見積り", L"見積もり", L"みつもり"},
                {L"見積", L"見積もり", L"みつもり"}, {L"立会い", L"立ち会い", L"たちあい"}, {L"付添い", L"付き添い", L"つきそい"},
                {L"仕組", L"仕組み", L"しくみ"}, {L"割当て", L"割り当て", L"わりあて"},
                {L"立替え", L"立て替え", L"たてかえ"}, {L"立替", L"立て替え", L"たてかえ"},
                {L"差替え", L"差し替え", L"さしかえ"}, {L"入替え", L"入れ替え", L"いれかえ"},
                {L"書込み", L"書き込み", L"かきこみ"}, {L"読込み", L"読み込み", L"よみこみ"},
                {L"取込み", L"取り込み", L"とりこみ"}, {L"持込み", L"持ち込み", L"もちこみ"},
                {L"持帰り", L"持ち帰り", L"もちかえり"}, {L"申立て", L"申し立て", L"もうしたて"}};
            static constexpr std::wstring_view kAfter = L"がをにはのでとへもやだ、。！？";
            for (const Okuri& o : kOkuri) {
                if (reading.find(o.readingHas) == std::wstring::npos) continue;
                size_t lastKanji = 0;
                for (size_t i = 0; i < o.to.size(); ++i) if (isKanjiCh(o.to[i])) lastKanji = i;
                const std::wstring_view tail = o.to.substr(lastKanji + 1);
                size_t pos = t.find(o.from);
                while (pos != std::wstring::npos) {
                    const size_t end = pos + o.from.size();
                    const wchar_t nx = end < t.size() ? t[end] : 0;
                    bool ok = nx ? kAfter.find(nx) != std::wstring_view::npos : !isKanjiCh(nextFirst());
                    if (ok && !tail.empty() && std::wstring_view(t).substr(end, tail.size()) == tail) ok = false;
                    if (!ok) { pos = t.find(o.from, pos + 1); continue; }
                    t.replace(pos, o.from.size(), o.to);
                    changed = true;
                    pos = t.find(o.from, pos + o.to.size());
                }
            }
        }
        // 2. お話 + する／ください
        if ((bits & 2) && reading.find(L"おはなし") != std::wstring::npos) {
            for (size_t pos = t.find(L"お話"); pos != std::wstring::npos; pos = t.find(L"お話", pos + 1)) {
                const std::wstring_view rest = std::wstring_view(t).substr(pos + 2);
                const bool suru = (rest.size() >= 2 && rest[0] == L'し' && std::wstring_view(L"たてまよなろ").find(rest[1]) != std::wstring_view::npos) ||
                                  rest.substr(0, 1) == L"す" || rest.substr(0, 1) == L"さ" || rest.substr(0, 2) == L"でき" ||
                                  rest.substr(0, 2) == L"くだ";
                if (!suru) continue;
                // the reading has the okurigana し and then the same kana (おはなしした, おはなしください)
                const std::wstring want = L"おはなし" + std::wstring(rest.substr(0, 2));
                if (reading.find(want) == std::wstring::npos) continue;
                t.insert(pos + 2, 1, L'し');
                changed = true;
            }
        }
        // 4. 他 (ほか)
        if ((bits & 4) && reading.find(L"ほか") != std::wstring::npos && reading.find(L"ほかん") == std::wstring::npos) {
            for (size_t pos = t.find(L'他'); pos != std::wstring::npos; pos = t.find(L'他', pos + 1)) {
                if (isKanjiCh(before(pos))) continue;
                // at the clause end look at the next clause (ほか|しゃの = 他社の stays)
                const wchar_t n1 = pos + 1 < t.size() ? t[pos + 1] : nextFirst();
                if (n1 && std::wstring_view(L"にのはもで、").find(n1) == std::wstring_view::npos) continue;
                t.replace(pos, 1, L"ほか");
                changed = true;
            }
        }
        // 8. words, 16. words in a context. guard 1 = not after an i-row kana (見たい変な is not 大変); guard 2 = no
        // Katakana next to it; guard 4 = a word ending follows (高すぎ|る,
        // not the surname 高杉|さん); guard 8 = として earlier in the sentence (課題として…が挙げられる);
        // left = what the text before the match ends with (the previous clause included).
        if (bits & 24) {
            struct Row { std::wstring_view from, to, readingHas; int guard; std::wstring_view left; int bit; };
            static constexpr Row kRows[] = {
                {L"ハガキ", L"はがき", L"はがき", 2, L"", 8}, {L"葉書", L"はがき", L"はがき", 0, L"", 8},
                {L"溢", L"あふ", L"あふ", 0, L"", 8}, {L"詫", L"わ", L"わび", 0, L"", 8}, {L"存知", L"存じ", L"ぞんじ", 0, L"", 8},
                {L"お身体", L"お体", L"おからだ", 0, L"", 8}, {L"クタクタ", L"くたくた", L"くたくた", 2, L"", 8},
                {L"バカ", L"ばか", L"ばか", 2, L"", 8}, {L"ダンシャリ", L"断捨離", L"だんしゃり", 2, L"", 8},
                {L"生物", L"生もの", L"なまもの", 0, L"", 8}, {L"食べ切", L"食べき", L"たべき", 0, L"", 8},
                {L"みなさん", L"皆さん", L"みなさん", 0, L"", 8}, {L"もたせ", L"持たせ", L"もたせ", 0, L"", 8},
                {L"流行っ", L"はやっ", L"はやっ", 0, L"", 8}, {L"流行る", L"はやる", L"はやる", 0, L"", 8},
                {L"流行ら", L"はやら", L"はやら", 0, L"", 8}, {L"流行り", L"はやり", L"はやり", 0, L"", 8},
                {L"流行れ", L"はやれ", L"はやれ", 0, L"", 8}, {L"喧嘩", L"げんか", L"げんか", 0, L"", 8},
                {L"胡麻", L"ごま", L"ごま", 0, L"", 8}, {L"出汁", L"だし", L"だし", 0, L"", 8}, {L"蕎麦", L"そば", L"そば", 0, L"", 8},
                {L"タバコ", L"たばこ", L"たばこ", 2, L"", 8}, {L"レイド", L"零度", L"れいど", 2, L"", 8},
                {L"些細", L"ささい", L"ささい", 0, L"", 8}, {L"たいへん", L"大変", L"たいへん", 1, L"", 8},
                {L"当該", L"とうがい", L"とうがい", 0, L"手洗い", 16}, {L"高杉", L"高すぎ", L"たかすぎ", 4, L"", 16},
                {L"下に", L"もとに", L"もとに", 0, L"を", 16}, {L"上げられる", L"挙げられる", L"あげられる", 8, L"が", 16},
                {L"上げられま", L"挙げられま", L"あげられま", 8, L"が", 16}};
            // Readings of this clause and the clauses before it in the current conversion (sentence-level hints).
            auto sentenceSoFar = [&]() -> std::wstring {
                std::wstring s;
                const bool hintsLive = !_clauseHints.empty() && GetTickCount64() - _clauseHintsTick < 120000;
                if (!_clauseList.empty() && hintsLive) {
                    for (size_t k = 0; k < _clauseList.size(); ++k) {
                        if (ThisClause134(k, reading)) break;
                        s += _clauseList[k];
                    }
                }
                return s + reading;
            };
            for (const Row& p : kRows) {
                if (!(bits & p.bit) || reading.find(p.readingHas) == std::wstring::npos) continue;
                size_t pos = t.find(p.from);
                while (pos != std::wstring::npos) {
                    const size_t end = pos + p.from.size();
                    const wchar_t nx = end < t.size() ? t[end] : 0;
                    bool ok = true;
                    if ((p.guard & 1) && std::wstring_view(L"いきしちにひみりぎじび").find(before(pos)) != std::wstring_view::npos) ok = false;
                    if ((p.guard & 2) && (isKataCh(before(pos)) || isKataCh(nx))) ok = false;
                    if (ok && (p.guard & 4)) {
                        const wchar_t n = nx ? nx : nextFirst();
                        if (n && std::wstring_view(L"、。！？!?るてたでまじだなねよっぞわ～ー").find(n) == std::wstring_view::npos) ok = false;
                    }
                    if (ok && (p.guard & 8)) {
                        const std::wstring s = sentenceSoFar();
                        const size_t te = s.find(L"として");
                        if (te == std::wstring::npos || te > s.rfind(p.readingHas)) ok = false;
                    }
                    if (ok && !p.left.empty()) {
                        const std::wstring b = (pos >= p.left.size()) ? t.substr(pos - p.left.size(), p.left.size())
                                                                      : (prevContext + t.substr(0, pos));
                        if (b.size() < p.left.size() || std::wstring_view(b).substr(b.size() - p.left.size()) != p.left) ok = false;
                    }
                    if (!ok) { pos = t.find(p.from, pos + 1); continue; }
                    t.replace(pos, p.from.size(), p.to);
                    changed = true;
                    pos = t.find(p.from, pos + p.to.size());
                }
            }
        }
        if (!changed || t == top.text) return;
        for (size_t k = 1; k < result.size(); ++k) {
            if (result[k].text != t) continue;
            CandidateItem it = std::move(result[k]);
            result.erase(result.begin() + (std::ptrdiff_t)k);
            result.insert(result.begin(), std::move(it));
            return;
        }
        result.insert(result.begin(), CandidateItem{ t, L"表記", false, false, false, false });
    }

    // v1.2.9 (ADDY_TUNE kata129, a sum of bits, default all on, 0 = as v1.2.8): Hiragana, Katakana or Latin letters
    // decided by the kind of word, on the #1 candidate after every other pass (7.11). The Katakana / Latin spelling
    // comes from many layers (Addy's dictionaries list グラグラ before ぐらぐら, the model prefers シワ / カラッと, the
    // practical dictionary writes Excel / LINE / GW); the rule is the same whichever layer chose it.
    //   1. Reduplicated mimetic words (ABAB: ぐらぐら, わくわく, ずきずき, ごろごろ) are written in Hiragana, as the
    //      model's dictionary also lists them; not inside a Katakana compound (タルタルソース) or before a Kanji
    //      (イヤイヤ期), not with ー (ピーピー: a sound written as a sound).
    //   2. Mimetic adverbs on ッ / リ (からっと, がらりと, すっきり): Hiragana.
    //   4. A verb or adjective whose stem came out in Katakana (バテそう, カビて, ケチらない, サボった, エグかった) is written
    //      in Hiragana when the model's dictionary has the same word in Hiragana too (バズる has none and stays); not as
    //      the second part of a compound (夏バテ, 時差ボケ).
    //   8. お / ご + a noun: ゴハン -> ご飯 when the model itself ranks ご飯 first; お宅 / お得 before a particle.
    //  16. A loanword typed in Kana that a dictionary wrote in Latin letters (Excel, LINE, Switch, FAX, GW) is written in
    //      Katakana unless the sentence is in an IT register (Latin letters elsewhere in it, or IT words); not for
    //      readings that spell out letters (ゆーあーるえる = URL). LINE stays when the sentence speaks of messages.
    void ApplyKata129(const std::wstring& reading, const std::wstring& prevContext, std::vector<CandidateItem>& result) const {
        if (result.empty() || reading.empty() || !_mappedStat.IsOpen()) return;
        const int bits = Tune(L"kata129", 31);
        if ((bits & 31) == 0) return;
        const CandidateItem& top = result[0];
        if (top.isUserWord || top.isAutoEnglish || top.annotation == L"学習" || top.annotation == L"連想学習") return;
        if (top.annotation == L"流行・ネット" || top.annotation == L"ネット・動画" || top.annotation == L"日英混合") return; // v1.2.9: trending / net words keep their spelling
        auto isKata = [](wchar_t c) { return (c >= 0x30A1 && c <= 0x30F6) || c == 0x30FC; };
        auto isHira = [](wchar_t c) { return c >= 0x3041 && c <= 0x3096; };
        auto isKanji = [](wchar_t c) { return (c >= 0x4E00 && c <= 0x9FFF) || c == L'々'; };
        auto isLatin = [](wchar_t c) { return (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z'); };
        auto toHira = [](std::wstring_view s) {
            std::wstring o(s);
            for (auto& c : o) if (c >= 0x30A1 && c <= 0x30F6) c = (wchar_t)(c - 0x60);
            return o;
        };
        auto toKata = [](std::wstring_view s) {
            std::wstring o(s);
            for (auto& c : o) if (c >= 0x3041 && c <= 0x3096) c = (wchar_t)(c + 0x60);
            return o;
        };
        // Tokens of the model's dictionary for a reading: is there one with this surface (and group)?
        auto hasTok = [&](const std::wstring& key, std::wstring_view surf, int group) {
            uint32_t cnt = 0;
            const AddyStatToken* toks = _mappedStat.Lookup(key, cnt);
            for (uint32_t i = 0; toks && i < cnt; ++i) {
                if (_mappedStat.Surface(toks[i]) != surf) continue;
                if (group < 0 || _mappedStat.GroupOf(toks[i].lid) == group) return true;
            }
            return false;
        };
        const bool hintsLive = !_clauseHints.empty() && GetTickCount64() - _clauseHintsTick < 120000;
        auto hintOf = [&](size_t k) -> std::wstring {
            if (hintsLive) if (const auto* h = HintAt134(k)) return *h;
            return {};
        };
        // first character of the next clause's sentence-level text (0 when none)
        auto nextFirst = [&]() -> wchar_t {
            if (_clauseList.empty() || !hintsLive) return 0;
            for (size_t k = 0; k + 1 < _clauseList.size(); ++k) {
                if (!ThisClause134(k, reading)) continue;
                const std::wstring h = hintOf(k + 1);
                return h.empty() ? 0 : h[0];
            }
            return 0;
        };
        std::wstring t = top.text;
        bool changed = false;
        // Katakana runs of t, as [start, end).
        auto nextRun = [&](size_t from, size_t& s, size_t& e) {
            s = from;
            while (s < t.size() && !isKata(t[s])) ++s;
            if (s >= t.size()) return false;
            e = s;
            while (e < t.size() && isKata(t[e])) ++e;
            return true;
        };
        if (bits & 7) {
            size_t s = 0, e = 0;
            for (size_t from = 0; nextRun(from, s, e); from = e) {
                const std::wstring run = t.substr(s, e - s);
                const std::wstring hr = toHira(run);
                if (run.find(L'ー') != std::wstring::npos || reading.find(hr) == std::wstring::npos) continue;
                const wchar_t pv = s > 0 ? t[s - 1] : (prevContext.empty() ? 0 : prevContext.back());
                const wchar_t nx = e < t.size() ? t[e] : 0;
                bool toH = false;
                // 1. ABAB
                if ((bits & 1) && (run.size() == 4 || run.size() == 6) && run.compare(0, run.size() / 2, run, run.size() / 2, run.size() / 2) == 0 &&
                    !isKata(pv) && !(nx && (isKata(nx) || isKanji(nx)))) {
                    static constexpr int kGroups[] = {MappedStatDict::G_ADVERB, MappedStatDict::G_NOUN, MappedStatDict::G_SAHEN,
                                                      MappedStatDict::G_NA_ADJ, MappedStatDict::G_ADV_NOUN};
                    for (int g : kGroups) if (hasTok(hr, hr, g)) { toH = true; break; }
                }
                // 2. ッ / リ adverbs: XYッと, XYリと, XッYリ
                if (!toH && (bits & 2) && !isKata(pv) && !(nx && (isKata(nx) || isKanji(nx)))) {
                    const bool tsuTo = run.size() == 3 && run[2] == L'ッ' && nx == L'と';
                    const bool riTo = run.size() == 3 && run[2] == L'リ' && nx == L'と';
                    const bool tsuRi = run.size() == 4 && run[1] == L'ッ' && run[3] == L'リ';
                    if ((tsuTo || riTo || tsuRi) && hasTok(hr, run, MappedStatDict::G_ADVERB) && hasTok(hr, hr, -1)) toH = true;
                }
                // 4. Katakana stem + Hiragana ending
                const wchar_t nx4 = nx ? nx : (e == t.size() ? nextFirst() : 0);
                if (!toH && (bits & 4) && run.size() >= 2 && nx4 && isHira(nx4) && !isKata(pv) && !isKanji(pv)) {
                    const wchar_t nx = nx4;
                    const bool particle = std::wstring_view(L"がをにはのもやへとでかだじ").find(nx) != std::wstring_view::npos;
                    // the stem as the model lists it with this very ending (けちら, さぼっ, かび): a Katakana and a Hiragana
                    // verb form (not メモ + し, a noun + する, though メモる is a verb too)
                    std::wstring cont;
                    for (size_t k = e; k < t.size() && k < e + 2 && isHira(t[k]); ++k) cont += t[k];
                    if (cont.empty()) cont = std::wstring(1, nx4);
                    for (size_t k = 0; !particle && k <= cont.size() && !toH; ++k) {
                        const std::wstring key = hr + cont.substr(0, k);
                        if (hasTok(key, key, MappedStatDict::G_VERB) && hasTok(key, run + cont.substr(0, k), MappedStatDict::G_VERB)) toH = true;
                    }
                    if (!toH && std::wstring_view(L"いくかけさそすめみ").find(nx) != std::wstring_view::npos) {
                        const std::wstring key = hr + L"い";
                        if (hasTok(key, key, MappedStatDict::G_ADJ) && hasTok(key, run + L"い", MappedStatDict::G_ADJ)) toH = true;
                    }
                }
                if (toH) { t.replace(s, run.size(), hr); changed = true; }
            }
        }
        // 8. お / ご + noun
        if (bits & 8) {
            size_t s = 0, e = 0;
            for (size_t from = 0; nextRun(from, s, e); from = e) {
                if (t[s] != L'オ' && t[s] != L'ゴ') continue;
                const std::wstring run = t.substr(s, e - s);
                const std::wstring hr = toHira(run);
                if (run.size() < 3 || run.find(L'ー') != std::wstring::npos || reading.find(hr) == std::wstring::npos) continue;
                const wchar_t pv = s > 0 ? t[s - 1] : (prevContext.empty() ? 0 : prevContext.back());
                const wchar_t nx = e < t.size() ? t[e] : 0;
                if (isKata(pv) || (nx && isKanji(nx))) continue;
                std::wstring to;
                // the model's own first choice among nouns is お / ご + Kanji
                uint32_t cnt = 0;
                const AddyStatToken* toks = _mappedStat.Lookup(hr, cnt);
                int kc = StatLattice::kInf, bc = StatLattice::kInf;
                std::wstring best;
                for (uint32_t i = 0; toks && i < cnt; ++i) {
                    const uint8_t g = _mappedStat.GroupOf(toks[i].lid);
                    if (g != MappedStatDict::G_NOUN && g != MappedStatDict::G_SAHEN && g != MappedStatDict::G_NA_ADJ) continue;
                    const std::wstring_view sv = _mappedStat.Surface(toks[i]);
                    if (sv == run) kc = std::min(kc, (int)toks[i].cost);
                    else if (sv.size() >= 2 && sv[0] == hr[0] && isKanji(sv[1]) && toks[i].cost < bc) { bc = toks[i].cost; best = std::wstring(sv); }
                }
                if (!best.empty() && bc <= kc) to = best;
                // お宅 / お得 before a particle (オタク / オトク as a noun on its own is another word)
                if (to.empty() && nx && std::wstring_view(L"のにへでをはも").find(nx) != std::wstring_view::npos) {
                    if (run == L"オタク") to = L"お宅";
                    else if (run == L"オトク") to = L"お得";
                }
                if (!to.empty()) { t.replace(s, run.size(), to); changed = true; e = s + to.size(); }
            }
        }
        // 16. Latin letters -> Katakana
        if ((bits & 16) && !top.isAutoEnglish) {
            size_t a = 0;
            while (a < t.size() && !isLatin(t[a])) ++a;
            if (a < t.size()) {
                size_t b = a;
                while (b < t.size() && (isLatin(t[b]) || (t[b] == L' ' && b + 1 < t.size() && isLatin(t[b + 1])))) ++b;
                const std::wstring latin = t.substr(a, b - a);
                // reading of the Latin run: the clause's Hiragana after it is the reading's end; before it, either the
                // same Hiragana or other text (二番|LINE): then the longest loanword the model knows ending there.
                const std::wstring tailT = t.substr(b);
                bool ok = !latin.empty();
                for (wchar_t c : tailT) if (!isHira(c) && std::wstring_view(L"、。！？").find(c) == std::wstring_view::npos) ok = false;
                for (size_t k = b; k < t.size(); ++k) if (isLatin(t[k])) ok = false; // one Latin run only
                std::wstring kana;
                if (ok && reading.size() > tailT.size() && reading.compare(reading.size() - tailT.size(), tailT.size(), tailT) == 0) {
                    const size_t rEnd = reading.size() - tailT.size();
                    const std::wstring headT = t.substr(0, a);
                    bool headHira = true;
                    for (wchar_t c : headT) if (!isHira(c)) headHira = false;
                    if (headHira) {
                        if (reading.compare(0, headT.size(), headT) == 0 && rEnd > headT.size()) kana = reading.substr(headT.size(), rEnd - headT.size());
                    } else {
                        for (size_t st = 1; st + 1 < rEnd && kana.empty(); ++st) {
                            const std::wstring x = reading.substr(st, rEnd - st);
                            if (hasTok(x, toKata(x), -1)) kana = x;
                        }
                    }
                }
                // v1.3.2 (ADDY_TUNE gw132, 0 = off): an abbreviation with Kanji after it (ゴールデンウィーク明けに, not GW明けに)
                if (!ok && kana.empty() && latin.size() >= 2 && latin.size() <= 3 && Tune(L"gw132", 1)) {
                    bool caps = true;
                    for (wchar_t c : latin) if (c < L'A' || c > L'Z') caps = false;
                    for (size_t k = b; k < t.size(); ++k) if (isLatin(t[k])) caps = false;
                    const std::wstring headT = t.substr(0, a);
                    if (caps && reading.compare(0, headT.size(), headT) == 0)
                        for (size_t len = reading.size() - headT.size(); len > latin.size() * 2 && kana.empty(); --len) {
                            const std::wstring x = reading.substr(headT.size(), len);
                            if (hasTok(x, latin, -1) && hasTok(x, toKata(x), -1)) kana = x;
                        }
                }
                for (wchar_t c : kana) if (!isHira(c) && c != L'ー') kana.clear();
                // readings that spell out letters (ゆーあーるえる, ぴーしー) are written in letters
                if (!kana.empty()) {
                    static constexpr std::wstring_view kLetters[] = {L"だぶりゅー", L"えっくす", L"えいち", L"でぃー", L"てぃー", L"じぇー",
                        L"あーる", L"きゅー", L"ぜっと", L"えー", L"びー", L"しー", L"いー", L"えふ", L"じー", L"あい", L"けー",
                        L"える", L"えむ", L"えぬ", L"おー", L"ぴー", L"えす", L"ゆー", L"ぶい", L"わい", L"ずぃー"};
                    size_t p = 0;
                    while (p < kana.size()) {
                        bool hit = false;
                        for (auto l : kLetters) if (kana.compare(p, l.size(), l) == 0) { p += l.size(); hit = true; break; }
                        if (!hit) break;
                    }
                    if (p == kana.size()) kana.clear();
                }
                if (!kana.empty()) {
                    // the whole sentence: readings and texts of the other clauses
                    std::wstring sentR, sentT = prevContext + t.substr(0, a) + t.substr(b);
                    if (hintsLive && !_clauseList.empty()) {
                        for (size_t k = 0; k < _clauseList.size(); ++k) {
                            sentR += _clauseList[k];
                            if (!ThisClause134(k, reading)) sentT += hintOf(k);
                        }
                    } else sentR = reading;
                    bool it = false;
                    for (wchar_t c : sentT) if (isLatin(c)) it = true;
                    static constexpr std::wstring_view kIt[] = {L"ぱそこん", L"ぷろぐらむ", L"さーばー", L"まくろ", L"こーど", L"あぷり",
                        L"いんすとーる", L"だうんろーど", L"ぶらうざ", L"そふと", L"げーむ", L"ふぁいる"};
                    for (auto w : kIt) if (sentR.find(w) != std::wstring::npos) it = true;
                    if (sentR == kana && prevContext.empty()) it = true; // typed on its own: the dictionary's spelling
                    if (!it && latin == L"LINE") {
                        static constexpr std::wstring_view kMsg[] = {L"おく", L"れんらく", L"へんしん", L"きどく", L"すたんぷ", L"つうわ",
                            L"ぐるーぷ", L"こうかん", L"とーく", L"あかうんと", L"めっせーじ", L"つうち", L"ともだち", L"みて", L"して"};
                        for (auto w : kMsg) if (sentR.find(w) != std::wstring::npos) it = true;
                    }
                    if (!it) { t.replace(a, latin.size(), toKata(kana)); changed = true; }
                }
            }
        }
        if (!changed || t == top.text) return;
        for (size_t k = 1; k < result.size(); ++k) {
            if (result[k].text != t) continue;
            CandidateItem it = std::move(result[k]);
            result.erase(result.begin() + (std::ptrdiff_t)k);
            result.insert(result.begin(), std::move(it));
            return;
        }
        result.insert(result.begin(), CandidateItem{ t, L"表記", false, false, false, false });
    }

    // v1.2.9 (ADDY_TUNE nota129, a sum of bits; 0 = as v1.2.8): the jouyou-Kanji rule as a mechanism instead of word
    // rows. The expected texts follow "常用漢字と標準の送りがな": a word written only with Kanji outside the jouyou
    // table (叩く, 竿, 吠える, 皺, 躓く, 贔屓, 痙攣 ...) is written in Kana, and so is a jouyou Kanji used with a reading
    // the table does not give it (家 read うち, 酷い read ひどい).
    //   1. A run of Kanji in the #1 text made only of non-jouyou Kanji is replaced by its reading (aligned with the
    //      clause reading through the Kana around it): 叩く -> たたく, 物干し竿 -> 物干しざお, 鯉のぼり -> こいのぼり.
    //      Proper nouns stay (spellings the model has only as names; before さん／様 ...), and 咳 / 炒 (written in Kanji
    //      by the texts of every set, 炒める 108 times in the generated sets).
    //   4. A run mixing jouyou Kanji takes the model's own spelling of the same reading made of the same jouyou Kanji
    //      and Kana (交ぜ書き: 漏洩 -> 漏えい, 濾過 -> ろ過, 雛人形 -> ひな人形, 七草粥 -> 七草がゆ) when its cost is within
    //      nota129mx (800) of the Kanji spelling; the Sino compounds the texts keep (剪定, 梱包, 稟議, 片栗粉, 莫大) are
    //      far rarer in Kana (+1500 or more). A compound the model does not know as one word: its first or last word
    //      (白味噌 -> 白みそ, 菖蒲湯 -> しょうぶ湯).
    //   8. ... including an all-Hiragana spelling (味噌 -> みそ) of the same word class, not 500 cheaper than the Kanji
    //      spelling and with no cheaper Kanji spelling of another word (大腿 stays: だいたい is 大体).
    //  64. A whole word the model has no other spelling for may still lose a mixed first / last word to Hiragana
    //      (味噌煮 -> みそ煮), never a part all outside the table (誹謗中傷, 竪穴住居 stay).
    //   2. Jouyou Kanji with a reading outside the table, only with exactly that reading: 家 (うち), 酷 (ひど),
    //      僅 (わず), 未だ (いまだ), 毎 (ごと), 益々, 漸く, 敢えて, 却って, 尚 (なお), 唯 (ただ), 旨 (うま), 仰 (おっしゃ) ...
    //  16. お宅 (not オタク) after の／各 or at the start before a particle; Kanji noun + やさん -> 屋さん.
    //  32. A plain non-past verb + からだ ending the sentence is "because", not 体 (増える体 -> 増えるからだ).
    static bool IsJouyouKanji129(wchar_t c) {
        static const std::vector<bool> table = [] {
            static constexpr std::wstring_view kJouyou =
                L"亜哀挨愛曖悪握圧扱宛嵐安案暗以衣位囲医依委威為畏胃尉異移萎偉椅彙意違維慰遺緯域育一壱逸茨芋引印因咽姻員院淫陰飲隠韻"
                L"右宇羽雨唄鬱畝浦運雲永泳英映栄営詠影鋭衛易疫益液駅悦越謁閲円延沿炎怨宴媛援園煙猿遠鉛塩演縁艶"
                L"汚王凹央応往押旺欧殴桜翁奥横岡屋億憶臆虞乙俺卸音恩温穏"
                L"下化火加可仮何花佳価果河苛科架夏家荷華菓貨渦過嫁暇禍靴寡歌箇稼課蚊牙瓦我画芽賀雅餓介回灰会快戒改怪拐悔海界皆械絵開階塊楷解潰壊懐諧貝外劾害崖涯街慨蓋該概骸垣柿各角拡革格核殻郭覚較隔閣確獲嚇穫学岳楽額顎掛潟括活喝渇割葛滑褐轄且株釜鎌刈干刊甘汗缶完肝官冠巻看陥乾勘患貫寒喚堪換敢棺款間閑勧寛幹感漢慣管関歓監緩憾還館環簡観韓艦鑑丸含岸岩玩眼頑顔願"
                L"企伎危机気岐希忌汽奇祈季紀軌既記起飢鬼帰基寄規亀喜幾揮期棋貴棄毀旗器畿輝機騎技宜偽欺義疑儀戯擬犠議菊吉喫詰却客脚逆虐九久及弓丘旧休吸朽臼求究泣急級糾宮救球給嗅窮牛去巨居拒拠挙虚許距魚御漁凶共叫狂京享供協況峡挟狭恐恭胸脅強教郷境橋矯鏡競響驚仰暁業凝曲局極玉巾斤均近金菌勤琴筋僅禁緊錦謹襟吟銀"
                L"区句苦駆具惧愚空偶遇隅串屈掘窟熊繰君訓勲薫軍郡群"
                L"兄刑形系径茎係型契計恵啓掲渓経蛍敬景軽傾携継詣慶憬稽憩警鶏芸迎鯨隙劇撃激桁欠穴血決結傑潔月犬件見券肩建研県倹兼剣拳軒健険圏堅検嫌献絹遣権憲賢謙鍵繭顕験懸元幻玄言弦限原現舷減源厳"
                L"己戸古呼固股虎孤弧故枯個庫湖雇誇鼓錮顧五互午呉後娯悟碁語誤護口工公勾孔功巧広甲交光向后好江考行坑孝抗攻更効幸拘肯侯厚恒洪皇紅荒郊香候校耕航貢降高康控梗黄喉慌港硬絞項溝鉱構綱酵稿興衡鋼講購乞号合拷剛傲豪克告谷刻国黒穀酷獄骨駒込頃今困昆恨根婚混痕紺魂墾懇"
                L"左佐沙査砂唆差詐鎖座挫才再災妻采砕宰栽彩採済祭斎細菜最裁債催塞歳載際埼在材剤財罪崎作削昨柵索策酢搾錯咲冊札刷刹拶殺察撮擦雑皿三山参桟蚕惨産傘散算酸賛残斬暫"
                L"士子支止氏仕史司四市矢旨死糸至伺志私使刺始姉枝祉肢姿思指施師恣紙脂視紫詞歯嗣試詩資飼誌雌摯賜諮示字寺次耳自似児事侍治持時滋慈辞磁餌璽鹿式識軸七叱失室疾執湿嫉漆質実芝写社車舎者射捨赦斜煮遮謝邪蛇尺借酌釈爵若弱寂手主守朱取狩首殊珠酒腫種趣寿受呪授需儒樹収囚州舟秀周宗拾秋臭修袖終羞習週就衆集愁酬醜蹴襲十汁充住柔重従渋銃獣縦叔祝宿淑粛縮塾熟出述術俊春瞬旬巡盾准殉純循順準潤遵処初所書庶暑署緒諸女如助序叙徐除小升少召匠床抄肖尚招承昇松沼昭宵将消症祥称笑唱商渉章紹訟勝掌晶焼焦硝粧詔証象傷奨照詳彰障憧衝賞償礁鐘上丈冗条状乗城浄剰常情場畳蒸縄壌嬢錠譲醸色拭食植殖飾触嘱織職辱尻心申伸臣芯身辛侵信津神唇娠振浸真針深紳進森診寝慎新審震薪親人刃仁尽迅甚陣尋腎"
                L"須図水吹垂炊帥粋衰推酔遂睡穂随髄枢崇数据杉裾寸"
                L"瀬是井世正生成西声制姓征性青斉政星牲省凄逝清盛婿晴勢聖誠精製誓静請整醒税夕斥石赤昔析席脊隻惜戚責跡積績籍切折拙窃接設雪摂節説舌絶千川仙占先宣専泉浅洗染扇栓旋船戦煎羨腺詮践箋銭潜線遷選薦繊鮮全前善然禅漸膳繕"
                L"狙阻祖租素措粗組疎訴塑遡礎双壮早争走奏相荘草送倉捜挿桑巣掃曹曽爽窓創喪痩葬装僧想層総遭槽踪操燥霜騒藻造像増憎蔵贈臓即束足促則息捉速側測俗族属賊続卒率存村孫尊損遜"
                L"他多汰打妥唾堕惰駄太対体耐待怠胎退帯泰堆袋逮替貸隊滞態戴大代台第題滝宅択沢卓拓託濯諾濁但達脱奪棚誰丹旦担単炭胆探淡短嘆端綻誕鍛団男段断弾暖談壇"
                L"地池知値恥致遅痴稚置緻竹畜逐蓄築秩窒茶着嫡中仲虫沖宙忠抽注昼柱衷酎鋳駐著貯丁弔庁兆町長挑帳張彫眺釣頂鳥朝貼超腸跳徴嘲潮澄調聴懲直勅捗沈珍朕陳賃鎮"
                L"追椎墜通痛塚漬坪爪鶴低呈廷弟定底抵邸亭貞帝訂庭逓停偵堤提程艇締諦泥的笛摘滴適敵溺迭哲鉄徹撤天典店点展添転填田伝殿電"
                L"斗吐妬徒途都渡塗賭土奴努度怒刀冬灯当投豆東到逃倒凍唐島桃討透党悼盗陶塔搭棟湯痘登答等筒統稲踏糖頭謄藤闘騰同洞胴動堂童道働銅導瞳峠匿特得督徳篤毒独読栃凸突届屯豚頓貪鈍曇丼"
                L"那奈内梨謎鍋南軟難二尼弐匂肉虹日入乳尿任妊忍認寧熱年念捻粘燃悩納能脳農濃"
                L"把波派破覇馬婆罵拝杯背肺俳配排敗廃輩売倍梅培陪媒買賠白伯拍泊迫剥舶博薄麦漠縛爆箱箸畑肌八鉢発髪伐抜罰閥反半氾犯帆汎伴判坂阪板版班畔般販斑飯搬煩頒範繁藩晩番蛮盤"
                L"比皮妃否批彼披肥非卑飛疲秘被悲扉費碑罷避尾眉美備微鼻膝肘匹必泌筆姫百氷表俵票評漂標苗秒病描猫品浜貧賓頻敏瓶"
                L"不夫父付布扶府怖阜附訃負赴浮婦符富普腐敷膚賦譜侮武部舞封風伏服副幅復福腹複覆払沸仏物粉紛雰噴墳憤奮分文聞"
                L"丙平兵併並柄陛閉塀幣弊蔽餅米壁璧癖別蔑片辺返変偏遍編弁便勉"
                L"歩保哺捕補舗母募墓慕暮簿方包芳邦奉宝抱放法泡胞俸倣峰砲崩訪報蜂豊飽褒縫亡乏忙坊妨忘防房肪某冒剖紡望傍帽棒貿貌暴膨謀頬北木朴牧睦僕墨撲没勃堀本奔翻凡盆"
                L"麻摩磨魔毎妹枚昧埋幕膜枕又末抹万満慢漫未味魅岬密蜜脈妙民眠矛務無夢霧娘名命明迷冥盟銘鳴滅免面綿麺茂模毛妄盲耗猛網目黙門紋問"
                L"冶夜野弥厄役約訳薬躍闇由油喩愉諭輸癒唯友有勇幽悠郵湧猶裕遊雄誘憂融優与予余誉預幼用羊妖洋要容庸揚揺葉陽溶腰様瘍踊窯養擁謡曜抑沃浴欲翌翼"
                L"拉裸羅来雷頼絡落酪辣乱卵覧濫藍欄吏利里理痢裏履璃離陸立律慄略柳流留竜粒隆硫侶旅虜慮了両良料涼猟陵量僚領寮療瞭糧力緑林厘倫輪隣臨"
                L"瑠涙累塁類令礼冷励戻例鈴零霊隷齢麗暦歴列劣烈裂恋連廉練錬呂炉賂路露老労弄郎朗浪廊楼漏籠六録麓論和話賄脇惑枠湾腕"
                // the 2010 table's own forms of three of them, and the iteration mark
                L"塡剝頰々";
            std::vector<bool> v(0x10000, false);
            for (wchar_t c : kJouyou) v[(size_t)c] = true;
            return v;
        }();
        return table[(size_t)c];
    }

    // v1.3.1 (ADDY_TUNE nota131, a sum of bits): text[ts, te) belongs to a word of Vocab131.inc, whose spelling is the usual one (胡蝶しのぶ, not
    // こちょうしのぶ): 1 = names, 2 = terms, 4 = words of the dictionaries, 8 = terms the model has too (褥瘡).
    static bool Listed131(const std::wstring& reading, const std::wstring& text, size_t ts, size_t te, int kinds) {
        if (!kinds || !_terms131) return false;
        const std::wstring_view rd(reading);
        for (size_t s = 0; s < rd.size(); ++s) {
            bool alive = true;
            for (size_t len = 1; alive && s + len <= rd.size(); ++len) {
                const auto f = AddyVocab::Find(rd.substr(s, len), alive, true);
                if (len < 3) continue;
                for (const AddyVocab::Entry* e = f.first; e != f.second; ++e) {
                    if (e->rid == 1 || !(kinds & (e->lid >= 1920 && e->lid <= 1929 ? 1 : e->rid == 2 ? 4 : e->rid == 3 ? 8 : 2))) continue;
                    const size_t n = std::wcslen(e->surface);
                    for (size_t p = text.find(e->surface); p != std::wstring::npos && p <= ts; p = text.find(e->surface, p + 1)) if (p + n >= te) return true;
                }
            }
        }
        return false;
    }
    // v1.3.1 (ADDY_TUNE street131, 0 = off): the name of a street ends in 通り (日比谷通り, 昭和通り); どおり is "as ..." (予定どおり). The
    // word in front tells: a place name of the model, or one of the words streets are called by.
    void ApplyStreet131(const std::wstring& reading, const std::wstring& prevContext, std::vector<CandidateItem>& result) const {
        if (result.empty() || !_mappedStat.IsOpen() || !Tune(L"street131", 1)) return;
        const CandidateItem& top = result[0];
        if (top.isUserWord || top.isAutoEnglish || top.annotation == L"学習" || top.annotation == L"連想学習") return;
        const size_t rp = reading.find(L"どおり"), tp = top.text.find(L"どおり");
        if (rp == std::wstring::npos || tp == std::wstring::npos) return;
        std::wstring frontText = top.text.substr(0, tp), frontRd = reading.substr(0, rp);
        if (rp == 0 && tp == 0) { // どおり is a clause of its own (大阪|どおり): the clause before it
            frontText = prevContext;
            for (size_t k = 1; k < _clauseList.size(); ++k) if (ThisClause134(k, reading)) { frontRd = _clauseList[k - 1]; break; }
        }
        if (frontText.empty()) return;
        if (reading.find(L"どおり", rp + 1) != std::wstring::npos || top.text.find(L"どおり", tp + 1) != std::wstring::npos) return;
        const std::wstring_view front = frontText;
        auto ends = [&](std::wstring_view s) { return front.size() >= s.size() && front.substr(front.size() - s.size()) == s; };
        static constexpr std::wstring_view kStreets[] = {
            L"中央", L"昭和", L"大正", L"明治", L"平成", L"平和", L"国際", L"文化", L"商店街", L"学園", L"公園", L"大学", L"病院", L"空港", L"市場", L"海岸", L"県庁",
            L"市役所", L"役場", L"銀座", L"環七", L"環八", L"外堀", L"内堀", L"並木", L"電車", L"馬車道", L"御堂筋", L"広小路", L"駅前", L"駅", L"寺", L"神社", L"丁目",
            L"桜", L"さくら", L"けやき", L"いちょう", L"ポプラ", L"レンガ", L"れんが", L"港", L"錦", L"緑"};
        bool street = false;
        for (auto s : kStreets) if (ends(s)) { street = true; break; }
        for (size_t len = 2; !street && len <= 9 && len <= frontRd.size(); ++len) {
            uint32_t cnt = 0;
            const AddyStatToken* toks = _mappedStat.Lookup(frontRd.substr(frontRd.size() - len), cnt);
            for (uint32_t i = 0; toks && i < cnt && !street; ++i) {
                if (toks[i].lid < 1924 || toks[i].lid > 1928) continue;
                const auto s = _mappedStat.Surface(toks[i]);
                street = s.size() >= 2 && ends(s);
            }
        }
        if (!street) return;
        std::wstring t = top.text;
        t.replace(tp, 3, L"通り");
        for (size_t k = 1; k < result.size(); ++k) {
            if (result[k].text != t) continue;
            CandidateItem it = std::move(result[k]);
            result.erase(result.begin() + (std::ptrdiff_t)k);
            result.insert(result.begin(), std::move(it));
            return;
        }
        result.insert(result.begin(), CandidateItem{ t, L"表記", false, false, false, false });
    }
    void ApplyNotation129(const std::wstring& reading, const std::wstring& prevContext,
                          std::vector<CandidateItem>& result) const {
        if (result.empty() || reading.empty() || !_mappedStat.IsOpen()) return;
        const int bits = Tune(L"nota129", 0x7fffffff);
        if ((bits & (1 | 2 | 16 | 32)) == 0) return;
        const CandidateItem& top = result[0];
        if (top.isUserWord || top.isAutoEnglish || top.annotation == L"学習" || top.annotation == L"連想学習") return;
        if (top.annotation == L"流行・ネット" || top.annotation == L"ネット・動画" || top.annotation == L"日英混合") return; // v1.2.9: trending / net words keep their spelling
        auto isKanjiCh = [](wchar_t c) { return (c >= 0x4E00 && c <= 0x9FFF) || (c >= 0x3400 && c <= 0x4DBF) || c == L'々'; };
        auto toHira = [](wchar_t c) -> wchar_t { return (c >= 0x30A1 && c <= 0x30F6) ? (wchar_t)(c - 0x60) : c; };
        const std::wstring& t = top.text;
        bool anyKanji = false;
        for (wchar_t c : t) if (isKanjiCh(c)) { anyKanji = true; break; }
        if (!anyKanji && !((bits & 16) && (t.find(L"オタク") != std::wstring::npos || t.find(L"やさん") != std::wstring::npos))) return;
        // Kanji runs of t: [ts, te) in t. Their readings come from aligning t with the reading: every non-Kanji
        // character of t must match the reading (Katakana as Hiragana), a Kanji run takes one or more reading chars.
        struct Run { size_t ts, te; std::wstring rd; bool ambiguous = false; bool set = false; };
        std::vector<Run> runs;
        for (size_t i = 0; i < t.size();) {
            if (!isKanjiCh(t[i])) { ++i; continue; }
            size_t j = i;
            while (j < t.size() && isKanjiCh(t[j])) ++j;
            runs.push_back(Run{ i, j, L"" });
            i = j;
        }
        if (runs.size() > 8 || t.size() > 40 || reading.size() > 60) return;
        // Enumerate the alignments (at most a few); a run whose reading differs between them is ambiguous.
        int found = 0, steps = 0;
        std::vector<std::wstring> cur(runs.size());
        std::function<void(size_t, size_t, size_t)> walk = [&](size_t ti, size_t ri, size_t k) {
            if (found >= 16 || ++steps > 20000) return;
            if (ti == t.size()) {
                if (ri != reading.size()) return;
                ++found;
                for (size_t q = 0; q < runs.size(); ++q) {
                    if (!runs[q].set) { runs[q].rd = cur[q]; runs[q].set = true; }
                    else if (runs[q].rd != cur[q]) runs[q].ambiguous = true;
                }
                return;
            }
            if (k < runs.size() && runs[k].ts == ti) {
                const size_t n = runs[k].te - runs[k].ts;
                for (size_t L = 1; L <= n * 6 && ri + L <= reading.size(); ++L) {
                    cur[k] = reading.substr(ri, L);
                    walk(runs[k].te, ri + L, k + 1);
                }
                return;
            }
            if (ri >= reading.size() || toHira(t[ti]) != reading[ri]) return;
            walk(ti + 1, ri + 1, k);
        };
        if (!runs.empty()) walk(0, 0, 0);
        if (found == 0 || steps > 20000) runs.clear();
        // only Kana in a run's reading
        auto allHira = [](const std::wstring& s) {
            for (wchar_t c : s) if (!(c >= 0x3041 && c <= 0x3096) && c != L'ー') return false;
            return !s.empty();
        };
        static constexpr std::wstring_view kKeepKanji = L"咳炒";
        // 2. jouyou Kanji read outside the table: {run, reading, what must follow ("" = anything)}
        struct Kun { std::wstring_view run, rd, next; };
        static constexpr Kun kKun[] = {
            {L"家", L"うち", L""}, {L"酷", L"ひど", L""}, {L"僅", L"わず", L"か"}, {L"未", L"いま", L"だ"}, {L"毎", L"ごと", L""},
            {L"益々", L"ますます", L""}, {L"漸", L"ようや", L"く"}, {L"敢", L"あ", L"えて"}, {L"却", L"かえ", L"って"},
            {L"尚", L"なお", L""}, {L"唯", L"ただ", L""}, {L"旨", L"うま", L""}, {L"仰", L"おっしゃ", L""},
            {L"此処", L"ここ", L""}, {L"其処", L"そこ", L""}, {L"何処", L"どこ", L""}, {L"貴方", L"あなた", L""},
            {L"即", L"すなわ", L"ち"}, {L"予", L"かね", L"て"}};
        auto isOut = [&](wchar_t c) {
            return c != L'々' && !IsJouyouKanji129(c) && kKeepKanji.find(c) == std::wstring_view::npos;
        };
        auto allOutK = [&](const std::wstring& s) {
            for (wchar_t c : s) if (!isOut(c) && c != L'々') return false;
            return !s.empty() && s[0] != L'々';
        };
        auto anyOut = [&](const std::wstring& s) { for (wchar_t c : s) if (isOut(c)) return true; return false; };
        const int mixGap = Tune(L"nota129mx", 800);
        // The spelling of a word (surface, rd) that has non-jouyou Kanji: "" = keep it.
        //   all non-jouyou -> its reading, unless the model knows the spelling only as a proper noun;
        //   mixed (bit 4) -> the model's own spelling of the same reading with only jouyou Kanji and Hiragana, made
        //   from the same Kanji (交ぜ書き: 味噌汁 -> みそ汁, 漏洩 -> 漏えい, 濾過 -> ろ過, 雛人形 -> ひな人形) or all
        //   Hiragana (味噌 -> みそ), when its cost is within nota129mx of the Kanji spelling (剪定, 梱包, 稟議, 片栗粉 stay).
        auto spell = [&](const std::wstring& surface, const std::wstring& rd, bool mustBeWord, bool mixedOnly) -> std::wstring {
            if (!anyOut(surface)) return L"";
            uint32_t cnt = 0;
            const AddyStatToken* toks = _mappedStat.Lookup(rd, cnt);
            int kc = INT_MAX;
            bool common = false;
            uint32_t groups = 0; // the model's word classes of the Kanji spelling (a Hiragana spelling must share one)
            for (uint32_t q = 0; q < cnt && toks; ++q) {
                if (_mappedStat.Surface(toks[q]) != surface) continue;
                kc = std::min(kc, (int)toks[q].cost);
                const uint8_t g = _mappedStat.GroupOf(toks[q].lid);
                if (g != MappedStatDict::G_PROPER) { common = true; if (g < 32) groups |= 1u << g; }
            }
            if (allOutK(surface)) {
                if (mixedOnly) return L"";
                if (kc != INT_MAX && !common) return L"";
                if (mustBeWord && kc == INT_MAX) return L"";
                return rd;
            }
            if (!(bits & 4) || kc == INT_MAX || !common) return L"";
            std::wstring best;
            int bc = INT_MAX;
            for (uint32_t q = 0; q < cnt && toks; ++q) {
                const std::wstring_view s = _mappedStat.Surface(toks[q]);
                if (s == surface || s.empty() || (int)toks[q].cost > kc + mixGap || (int)toks[q].cost >= bc) continue;
                if (_mappedStat.GroupOf(toks[q].lid) == MappedStatDict::G_PROPER) continue;
                bool ok = true, hasK = false;
                for (wchar_t c : s) {
                    if (c >= 0x3041 && c <= 0x3096) continue;
                    if (isKanjiCh(c) && c != L'々' && IsJouyouKanji129(c) && surface.find(c) != std::wstring::npos) { hasK = true; continue; }
                    ok = false;
                    break;
                }
                if (!ok || (!hasK && (s != rd || !(bits & 8)))) continue;
                if (mixedOnly && hasK) continue;
                const uint8_t ag = _mappedStat.GroupOf(toks[q].lid);
                if (!hasK && !(ag < 32 && (groups & (1u << ag)))) continue;
                // a Hiragana spelling far more frequent than the Kanji one is another word (大腿 / だいたい)
                if (!hasK && (int)toks[q].cost < kc - 500) continue;
                // ... and so it is when a word with another Kanji spelling is more frequent (だいたい = 大体, not 大腿)
                if (!hasK) {
                    bool rival = false;
                    for (uint32_t z = 0; z < cnt && !rival; ++z) {
                        const std::wstring_view zs = _mappedStat.Surface(toks[z]);
                        if (zs == surface || (int)toks[z].cost >= kc || _mappedStat.GroupOf(toks[z].lid) == MappedStatDict::G_PROPER) continue;
                        for (wchar_t c : zs) if (isKanjiCh(c)) { rival = true; break; }
                    }
                    if (rival) continue;
                }
                best = std::wstring(s);
                bc = toks[q].cost;
            }
            return best;
        };
        std::wstring out;
        size_t last = 0;
        bool changed = false;
        for (const Run& r : runs) {
            if (r.ambiguous || !r.set || !allHira(r.rd)) continue;
            const std::wstring run = t.substr(r.ts, r.te - r.ts);
            if (anyOut(run) && Listed131(reading, t, r.ts, r.te, Tune(L"nota131", 11))) continue; // v1.3.1
            // v1.2.10: set words keep their Kanji (濡れ衣, not ぬれ衣)
            if ((Tune(L"nota1211", 0x7fffffff) & 1) && anyOut(run)) {
                if (NameRun1211(run, r.rd)) continue; // 樋口君, 柏市
                // a name of the model with Kana inside: 霞が関, 芦ノ湖 (also 霞が関駅)
                bool name = false;
                for (const Run& r2 : runs) {
                    if (name || r2.ambiguous || !r2.set || r2.ts <= r.te || r2.ts > r.te + 2) continue;
                    std::wstring mid = t.substr(r.te, r2.ts - r.te), midRd = mid;
                    for (wchar_t& c : midRd) c = toHira(c);
                    for (size_t a = r2.te - r2.ts; a > 0 && !name; --a)
                        for (size_t j = r2.rd.size(); j > 0 && !name; --j)
                            name = IsProper1211(r.rd + midRd + r2.rd.substr(0, j), run + mid + t.substr(r2.ts, a));
                }
                if (name) continue;
            }
            if (CuratedOn(32) && (t.compare(r.ts, 3, L"濡れ衣") == 0 || t.compare(r.ts, 5, L"蝶ネクタイ") == 0 || run == L"胡蝶蘭" || run.compare(0, 2, L"八幡") == 0)) continue;
            std::wstring repl;
            if ((bits & 1) && anyOut(run)) {
                const std::wstring_view after = std::wstring_view(t).substr(r.te);
                const bool name = after.substr(0, 2) == L"さん" || after.substr(0, 2) == L"くん" || after.substr(0, 1) == L"様" ||
                                  after.substr(0, 1) == L"氏" || after.substr(0, 3) == L"ちゃん";
                if (!name) {
                    repl = spell(run, r.rd, false, false);
                    // a compound the model does not know as one word: its first or last word (味噌|煮, 白|味噌)
                    if (repl.empty() && !allOutK(run) && (bits & 4) && run.size() >= 3 &&
                        !(CuratedOn(32) && std::wstring_view(L"宮社寺").find(run.back()) != std::wstring_view::npos)) { // 八幡宮
                        uint32_t cnt = 0;
                        bool whole = false;
                        const AddyStatToken* toks = _mappedStat.Lookup(r.rd, cnt);
                        // (a whole word the model also spells otherwise is decided as a whole: 片栗粉 / かたくり粉)
                        bool other = false;
                        for (uint32_t q = 0; q < cnt && toks; ++q) {
                            if (_mappedStat.Surface(toks[q]) == run) whole = true;
                            else if (_mappedStat.GroupOf(toks[q].lid) != MappedStatDict::G_PROPER) other = true;
                        }
                        if (!(bits & 64)) other = true;
                        // a whole word with no other spelling: only a mixed part of it (味噌|煮), never a part all
                        // outside the table (誹謗|中傷, 竪穴|住居 stay)
                        const bool mixedOnly = whole && !other;
                        if (mixedOnly) whole = false;
                        for (size_t a = 1; !whole && a < run.size() && repl.empty(); ++a) {
                            for (size_t j = 1; j < r.rd.size() && repl.empty(); ++j) {
                                const std::wstring s1 = run.substr(0, a), s2 = run.substr(a);
                                const std::wstring r1 = r.rd.substr(0, j), r2 = r.rd.substr(j);
                                if (anyOut(s1) && !anyOut(s2)) {
                                    const std::wstring w = spell(s1, r1, true, mixedOnly);
                                    if (!w.empty()) repl = w + s2;
                                } else if (anyOut(s2) && !anyOut(s1)) {
                                    const std::wstring w = spell(s2, r2, true, mixedOnly);
                                    if (!w.empty()) repl = s1 + w;
                                }
                            }
                        }
                    }
                }
            }
            if (repl.empty() && (bits & 2)) {
                for (const Kun& k : kKun) {
                    if (run != k.run || r.rd != k.rd) continue;
                    if (!k.next.empty() && std::wstring_view(t).substr(r.te, k.next.size()) != k.next) continue;
                    repl = r.rd;
                    break;
                }
            }
            if (repl.empty() || repl == run) continue;
            out += t.substr(last, r.ts - last);
            out += repl;
            last = r.te;
            changed = true;
        }
        out += t.substr(last);
        // 16. お + noun: the house of the person addressed is お宅, not the Katakana オタク (fan): after の／各 or at the
        //     start, before a particle (お宅の庭, 田中さんのお宅に, 各お宅へ). A shop + さん is 屋さん after a Kanji noun
        //     (水道やさん -> 水道屋さん; written 屋さん 48 times in the tuning sets, やさん never).
        if (bits & 16) {
            for (size_t pos = out.find(L"オタク"); pos != std::wstring::npos; pos = out.find(L"オタク", pos + 1)) {
                if (reading.find(L"おたく") == std::wstring::npos) break;
                wchar_t b = pos > 0 ? out[pos - 1] : (prevContext.empty() ? 0 : prevContext.back());
                const wchar_t n = pos + 3 < out.size() ? out[pos + 3] : 0;
                const bool leftOk = b == 0 || b == L'の' || b == L'各' || b == L'、';
                const bool rightOk = n == 0 || std::wstring_view(L"のにへはがでをも、").find(n) != std::wstring_view::npos;
                if (!leftOk || !rightOk) continue;
                out.replace(pos, 3, L"お宅");
                changed = true;
            }
            if (reading.find(L"やさん") != std::wstring::npos) {
                for (size_t pos = out.find(L"やさん"); pos != std::wstring::npos; pos = out.find(L"やさん", pos + 1)) {
                    const wchar_t b = pos > 0 ? out[pos - 1] : (prevContext.empty() ? 0 : prevContext.back());
                    if (!isKanjiCh(b)) continue;
                    out[pos] = L'屋';
                    changed = true;
                }
            }
        }
        // 32. A verb's plain form + からだ ending the sentence is the explanation "…からだ" (because), not 体 (body):
        //     凍ると体積が増えるからだ, 気圧が急に変わるからだ. Only after a non-past verb ending (う-row Kana), with
        //     nothing after it in the clause and no clause after it but punctuation.
        const wchar_t beforeKarada = out.size() >= 2 ? out[out.size() - 2] : (prevContext.empty() ? 0 : prevContext.back());
        if ((bits & 32) && !out.empty() && out.back() == L'体' && reading.size() >= 3 &&
            reading.compare(reading.size() - 3, 3, L"からだ") == 0 && beforeKarada &&
            std::wstring_view(L"うくすつぬぶむるぐ").find(beforeKarada) != std::wstring_view::npos &&
            (out.size() == 1 ? reading.size() == 3 : (reading.size() >= 4 && reading[reading.size() - 4] == beforeKarada))) {
            bool lastClause = true;
            const bool hintsLive = !_clauseHints.empty() && GetTickCount64() - _clauseHintsTick < 120000;
            if (hintsLive) {
                for (size_t k = 0; k < _clauseList.size(); ++k) {
                    if (!ThisClause134(k, reading)) continue;
                    for (size_t j = k + 1; j < _clauseList.size(); ++j) {
                        const std::wstring& nx = _clauseList[j];
                        if (nx.empty() || std::wstring_view(L"、。！？!?").find(nx[0]) == std::wstring_view::npos) { lastClause = false; break; }
                    }
                    break;
                }
            }
            if (lastClause) {
                out.replace(out.size() - 1, 1, L"からだ");
                changed = true;
            }
        }
        if (!changed) return;
        if (out == top.text) return;
        for (size_t k = 1; k < result.size(); ++k) {
            if (result[k].text != out) continue;
            CandidateItem it = std::move(result[k]);
            result.erase(result.begin() + (std::ptrdiff_t)k);
            result.insert(result.begin(), std::move(it));
            return;
        }
        result.insert(result.begin(), CandidateItem{ out, L"表記", false, false, false, false });
    }

    // v1.2.8 wave 2 (ADDY_TUNE verb128b, a sum of bits, default all on; bit 1 is in ArbitrateMsWithStat): verbs whose
    // spelling the clause's own conversion cannot see, decided by the grammar around them. The text before the clause
    // (prevContext) is the left side and the next clause's reading the right side, so a rule also works at a boundary.
    //   4. お + a verb's 連用形 + する / できる / いたす / ください / いただく (謙譲・尊敬) keeps the 連用形's okurigana where
    //      the same reading is also a noun written without it: お話した -> お話しした, お話ください -> お話しください.
    //   8. (な-adjective | ご + noun) + に + なれる is the potential of なる (素直になれない, ご利用になれます), not 慣れる.
    //  16. A quotation (predicate + と / って, or とは; not a Kana noun + と: あなたと行った) + いっ- is 言う, also with a
    //      short adverbial in between:
    //      下がったってニュースで言ってました, 連絡してって言ったじゃん, いいって、もう一度言っておいて.
    //  32. … として … が + あげられる is 挙げられる (課題として…が挙げられる).
    //  64. The verbs of the compound particles によって / による, につれて, において in a form or context the particle
    //      never takes: よっ + た / てみよう / ていこう / てから (よったら only with a collocation row for 寄る), よる +
    //      つもり / 予定, つれて + いく / くる, (noun / を) + つれ, に + おいて + くる / ある / おく.
    // None of them undoes the notation passes run before (7.6 - 7.8): a change touching what they rewrote is dropped.
    // 128. (G31 in PolishTopCandidate) 写真を + a compound verb the dictionary has with 取 only stays 取 (取り出したい).
    // 256. N + の + 連用形 + 方 takes the collocation rows of N + を (写真の撮り方, スクショの撮り方).
    // 512. <noun>が + …すぎて + a negative potential takes the rows of <noun> + を (写真が大きすぎて送れない, not 遅れない).
    // 1024. noun + particle + a verb left in Kana inside one clause: the collocation lemma rows (動画にとっておいた).
    // 2048 / 4096 / 8192. The lemma rows also across an argument between (表紙に|推しが|のっている), after an adverbial
    //      (サイズを|一つあげた), and for a stem cut off from its ending (コードが|おさえ|られない).
    void ApplyVerb128b(const std::wstring& reading, const std::wstring& prevContext,
                       std::vector<CandidateItem>& result, const std::wstring& preNotation) const {
        if (result.empty() || reading.empty() || !_mappedStat.IsOpen()) return;
        const int bits = Tune(L"verb128b", 0x7fffffff);
        if ((bits & (4 | 8 | 16 | 32 | 64 | 256 | 512 | 1024 | 2048 | 4096 | 8192)) == 0) return;
        for (wchar_t c : reading) if (!((c >= 0x3041 && c <= 0x3096) || c == L'ー')) return;
        const CandidateItem& top = result[0];
        if (top.isUserWord || top.isAutoEnglish || top.annotation == L"学習" || top.annotation == L"連想学習") return;
        auto isKanjiCh = [](wchar_t c) { return (c >= 0x4E00 && c <= 0x9FFF) || c == L'々'; };
        auto isHiraCh = [](wchar_t c) { return c >= 0x3041 && c <= 0x3096; };
        auto isKataCh = [](wchar_t c) { return c >= 0x30A1 && c <= 0x30FC; };
        std::wstring t = top.text;
        // The readings of the clauses next to this one (the sentence's clause split), and the text of the whole
        // sentence before this clause: the sentence conversion's clauses before the previous one + prevContext.
        std::wstring prevReading, nextReading, left = prevContext;
        if (!_clauseHints.empty() && GetTickCount64() - _clauseHintsTick < 120000) {
            for (size_t k = 0; k < _clauseList.size(); ++k) {
                if (!ThisClause134(k, reading)) continue;
                if (k > 0) prevReading = _clauseList[k - 1];
                if (k + 1 < _clauseList.size()) nextReading = _clauseList[k + 1];
                std::wstring wide;
                for (size_t j = 0; j + 1 < k; ++j) {
                    const std::wstring* hs = HintAt134(j);
                    wide += hs ? *hs : _clauseList[j];
                }
                left = wide + prevContext;
                break;
            }
        }
        auto before = [&](size_t pos, size_t back) -> wchar_t {
            if (pos >= back) return t[pos - back];
            const size_t k = back - pos;
            return left.size() >= k ? left[left.size() - k] : 0;
        };
        // Position in the reading of t[p] when everything after t[p] is Kana ending the reading as well.
        auto readPos = [&](size_t p) -> size_t {
            const size_t tail = t.size() - p - 1;
            if (tail + 1 > reading.size()) return std::wstring::npos;
            for (size_t i = p + 1; i < t.size(); ++i) if (!isHiraCh(t[i])) return std::wstring::npos;
            if (reading.compare(reading.size() - tail, tail, t, p + 1, tail) != 0) return std::wstring::npos;
            return reading.size() - tail - 1;
        };
        bool changed = false;
        // 4. お + 連用形 + する
        if (bits & 4) {
            for (size_t pos = 0; pos + 1 < t.size(); ++pos) {
                if (t[pos] != L'お' || !isKanjiCh(t[pos + 1])) continue;
                size_t e = pos + 1;
                while (e < t.size() && isKanjiCh(t[e])) ++e;
                if (e - pos - 1 > 2 || pos >= reading.size()) continue;
                bool ok = reading.compare(0, pos + 1, t, 0, pos + 1) == 0;
                for (size_t i = 0; i < pos && ok; ++i) if (!isHiraCh(t[i])) ok = false;
                for (size_t i = e; i < t.size() && ok; ++i) if (!isHiraCh(t[i])) ok = false;
                const size_t restLen = t.size() - e;
                if (!ok || reading.size() < pos + 1 + restLen + 2 ||
                    reading.compare(reading.size() - restLen, restLen, t, e, restLen) != 0) continue;
                const std::wstring rN = reading.substr(pos + 1, reading.size() - restLen - pos - 1);
                if (rN.size() < 2 || rN.back() != L'し') continue;
                const std::wstring_view after = restLen ? std::wstring_view(t).substr(e) : std::wstring_view(nextReading);
                static constexpr std::wstring_view kSuru[] = {L"し", L"す", L"さ", L"せ", L"でき", L"いた", L"くだ"};
                bool suru = false;
                for (auto s : kSuru) if (after.substr(0, s.size()) == s) { suru = true; break; }
                if (!suru || after.substr(0, 2) == L"しか") continue;
                const std::wstring want = t.substr(pos + 1, e - pos - 1) + L"し";
                uint32_t cnt = 0;
                const AddyStatToken* toks = _mappedStat.Lookup(rN, cnt);
                bool verb = false;
                for (uint32_t q = 0; toks && q < cnt && !verb; ++q) {
                    verb = _mappedStat.GroupOf(toks[q].lid) == MappedStatDict::G_VERB && _mappedStat.Surface(toks[q]) == want;
                }
                if (!verb) continue;
                t.insert(e, L"し");
                changed = true;
                break;
            }
        }
        // 8. に + なれる
        if (bits & 8) {
            for (size_t pos = t.find(L"慣れ"); pos != std::wstring::npos; pos = t.find(L"慣れ", pos + 1)) {
                if (before(pos, 1) != L'に') continue;
                size_t back = 2;
                while (back <= pos + left.size() && isKanjiCh(before(pos, back))) ++back;
                if (back == 2) continue;
                // ご + a Sino-Japanese verbal noun (ご利用になれます; not お: お仕事に慣れる; not a noun: ご近所に慣れる)
                bool become = false;
                if (before(pos, back) == L'ご') {
                    std::wstring run, runR;
                    for (size_t k = back - 1; k >= 2; --k) run += before(pos, k);
                    const size_t tailLen = t.size() - pos - 2;
                    if (pos == back && t[0] == L'ご' && reading.size() > tailLen + 4) {
                        // ご + noun + に inside this clause, from its start
                        runR = reading.substr(1, reading.size() - tailLen - 3 - 1);
                    } else if (pos == 0 && prevReading.size() >= 3 && prevReading.back() == L'に') {
                        // the clause before is (ご +) the noun + に
                        runR = prevReading[0] == L'ご' ? prevReading.substr(1, prevReading.size() - 2) : prevReading.substr(0, prevReading.size() - 1);
                    }
                    uint32_t cnt = 0;
                    const AddyStatToken* toks = runR.empty() ? nullptr : _mappedStat.Lookup(runR, cnt);
                    for (uint32_t q = 0; toks && q < cnt && !become; ++q) {
                        become = _mappedStat.GroupOf(toks[q].lid) == MappedStatDict::G_SAHEN && _mappedStat.Surface(toks[q]) == run;
                    }
                }
                // a な-adjective: the clause before is that word + に (すなおに / 素直に) in the model's dictionary
                if (!become && pos == 0 && prevReading.size() >= 3 && prevReading.back() == L'に' && prevContext.size() >= back - 1) {
                    const std::wstring noun = prevContext.substr(prevContext.size() - (back - 1), back - 2);
                    uint32_t cnt = 0;
                    const AddyStatToken* toks = _mappedStat.Lookup(prevReading.substr(0, prevReading.size() - 1), cnt);
                    for (uint32_t q = 0; toks && q < cnt && !become; ++q) {
                        become = _mappedStat.GroupOf(toks[q].lid) == MappedStatDict::G_NA_ADJ && _mappedStat.Surface(toks[q]) == noun;
                    }
                }
                if (!become) continue;
                t.replace(pos, 2, L"なれ");
                changed = true;
            }
        }
        // 16. quotation + 言う
        if (bits & 16) {
            static constexpr std::wstring_view kPredQ = L"ただいるうくすつむぶぐぬねよなてわかぞさ";
            static constexpr std::wstring_view kPredT = L"ただいるうくすつむぶぐぬねよなかわぞ";
            // what may stand between the quotation and the verb: 、, もう / よく / また, a noun (+ で)
            auto midOk = [&](std::wstring_view m) {
                if (!m.empty() && m[0] == L'、') m.remove_prefix(1);
                static constexpr std::wstring_view kAdv[] = {L"もう", L"よく", L"また"};
                for (auto adv : kAdv) if (m.substr(0, adv.size()) == adv) { m.remove_prefix(adv.size()); break; }
                size_t i = 0;
                while (i < m.size() && (isKanjiCh(m[i]) || isKataCh(m[i]))) ++i;
                return i == m.size() || (i > 0 && i + 1 == m.size() && m[i] == L'で');
            };
            for (size_t p = 0; p + 2 < t.size(); ++p) {
                if (!((t[p] == L'い' || t[p] == L'行') && t[p + 1] == L'っ')) continue;
                if (std::wstring_view(L"てた").find(t[p + 2]) == std::wstring_view::npos) continue;
                const std::wstring_view after = std::wstring_view(t).substr(p + 3);
                if (t[p + 2] == L'て' && !after.empty() && std::wstring_view(L"きくこら").find(after[0]) != std::wstring_view::npos) continue;
                const size_t rp = readPos(p);
                if (rp == std::wstring::npos || reading.compare(rp, 2, L"いっ") != 0) continue;
                const std::wstring lp = left + t.substr(0, p);
                // (the end of a predicate, not of a Kana noun: あなた|と, みんな|と行った is a companion. な only as the
                //  prohibitive after a dictionary form, 行くな; た not after な)
                auto predEnd = [&](size_t i) {
                    const wchar_t pc = i > 0 ? lp[i - 1] : 0;
                    if (lp[i] == L'な') return std::wstring_view(L"るうくすつむぶぐぬ").find(pc) != std::wstring_view::npos;
                    if (lp[i] == L'た') return pc != L'な';
                    return true;
                };
                bool quote = false;
                for (size_t gap = 0; gap <= 6 && gap + 2 <= lp.size() && !quote; ++gap) {
                    const size_t qe = lp.size() - gap;
                    if (!midOk(std::wstring_view(lp).substr(qe))) continue;
                    if (lp.compare(qe - 2, 2, L"とは") == 0 && (qe < 3 || predEnd(qe - 3))) quote = true;
                    else if (qe >= 3 && lp.compare(qe - 2, 2, L"って") == 0 && kPredQ.find(lp[qe - 3]) != std::wstring_view::npos &&
                             predEnd(qe - 3)) quote = true;
                    else if (lp[qe - 1] == L'と' && kPredT.find(lp[qe - 2]) != std::wstring_view::npos && predEnd(qe - 2)) quote = true;
                }
                if (!quote) continue;
                t[p] = L'言';
                changed = true;
            }
        }
        // 32. として … が挙げられる
        if ((bits & 32) && reading.compare(0, 4, L"あげられ") == 0 && t.compare(0, 4, L"上げられ") == 0 &&
            before(0, 1) == L'が' && left.find(L"として") != std::wstring::npos) {
            t[0] = L'挙';
            changed = true;
        }
        // 64. compound-particle verbs: 寄る, 連れる, 置く
        if (bits & 64) {
            static constexpr std::wstring_view kParticle = L"はがをにへとでもやのかよねな";
            for (size_t p = 0; p + 1 < t.size(); ++p) {
                if (!isHiraCh(t[p]) || readPos(p) == std::wstring::npos) continue;
                const std::wstring_view rest = std::wstring_view(t).substr(p);
                const wchar_t b1 = before(p, 1);
                const bool nounLeft = isKanjiCh(b1) || isKataCh(b1);
                wchar_t k = 0;
                if (rest.substr(0, 2) == L"よっ" && (b1 == L'に' || b1 == L'へ' || (b1 == L'も' && before(p, 1 + 1) == L'に') || nounLeft)) {
                    const std::wstring_view r = rest.substr(2);
                    // (only forms the particle によって cannot be followed by in a plain sentence: the volitional and polite
                    //  forms and から. Not ていく / てきた / てくる / てみた: 人によって|行く場所, 日によって|来たり, 見た目)
                    static constexpr std::wstring_view kSub[] = {L"てみよう", L"てみま", L"ていこ", L"てこう", L"てから"};
                    bool form = r.substr(0, 1) == L"た" || (r.empty() && nextReading.compare(0, 1, L"た") == 0);
                    // (よったら is also the conditional of the particle, 場合によったら: only with a row for 寄る and that noun)
                    if (r.substr(0, 2) == L"たら" || (r.empty() && nextReading.compare(0, 2, L"たら") == 0)) {
                        std::wstring w;
                        size_t lr = 0;
                        const size_t rp = readPos(p);
                        form = statTuning.useCollocations && rp != std::wstring::npos &&
                               CollocationTable::Get().DecideSecond(left + t.substr(0, p), reading.substr(rp) + (r.empty() ? nextReading : std::wstring()),
                                                                    w, &lr, true, nullptr) && !w.empty() && w[0] == L'寄';
                    }
                    for (auto s : kSub) if (r.substr(0, s.size()) == s) form = true;
                    if (r == L"て") {
                        static constexpr std::wstring_view kNext[] = {L"いこう", L"みよう", L"かえろう", L"こう"};
                        for (auto s : kNext) if (nextReading == s) form = true;
                    }
                    if (form) k = L'寄';
                } else if (rest == L"よる" && b1 == L'に' &&
                           (nextReading.compare(0, 3, L"つもり") == 0 || nextReading.compare(0, 3, L"よてい") == 0)) {
                    k = L'寄';
                } else if (rest.substr(0, 2) == L"つれ" && b1 != L'も') {
                    const std::wstring_view r = rest.substr(2);
                    const bool going = r.substr(0, 2) == L"てい" || r.substr(0, 2) == L"てき" || r.substr(0, 2) == L"てく" ||
                                       r.substr(0, 2) == L"てこ" || r.substr(0, 2) == L"てっ" || r.substr(0, 3) == L"てかえ";
                    // (a Hiragana before it only across a clause boundary: 子どもたち|つれて, not 裾のほつれ)
                    const bool objLeft = b1 == L'を' || b1 == L'、' || nounLeft ||
                                         (p == 0 && isHiraCh(b1) && kParticle.find(b1) == std::wstring_view::npos);
                    if (going && (b1 == L'に' || b1 == L'へ' || objLeft)) k = L'連';
                    else if (objLeft && b1 != 0 && !r.empty() &&
                             (r[0] == L'て' || std::wstring_view(L"がはをのと").find(r[0]) != std::wstring_view::npos)) k = L'連';
                } else if (rest.substr(0, 3) == L"おいて" && b1 == L'に') {
                    const std::wstring_view r = rest.substr(3);
                    static constexpr std::wstring_view kSub[] = {L"きた", L"きちゃ", L"きて", L"きま", L"くる", L"くれ", L"こう",
                                                                 L"ある", L"あり", L"おく", L"おい", L"おき", L"おこう"};
                    for (auto s : kSub) if (r.substr(0, s.size()) == s) k = L'置';
                }
                if (k) { t[p] = k; changed = true; }
            }
        }
        // 256. N + の + 連用形 + 方: the noun is the verb's object, as in N + を + the verb (写真の撮り方 = 写真を撮る): the
        //      collocation table's を / が rows for that noun name the verb's Kanji.
        if ((bits & 256) && statTuning.useCollocations && left.size() >= 2 && left.back() == L'の' &&
            (isKanjiCh(left[left.size() - 2]) || isKataCh(left[left.size() - 2]))) {
            const size_t kp = reading.find(L"かた");
            if (kp != std::wstring::npos && kp >= 2 && kp <= 4) {
                std::wstring asObject = left;
                asObject.back() = L'を';
                std::wstring want;
                size_t lemRest = 0;
                if (CollocationTable::Get().DecideSecond(asObject, reading, want, &lemRest, true, nullptr) &&
                    lemRest > 0 && lemRest < want.size() && reading.size() - lemRest < kp) {
                    const size_t stemR = reading.size() - lemRest;
                    std::wstring stemS = want.substr(0, want.size() - lemRest);
                    size_t ts = 0; // the clause text's spelling of the stem: the same Kana, or its leading Kanji
                    if (t.compare(0, stemR, reading, 0, stemR) == 0) ts = stemR;
                    else {
                        // its leading Kanji, followed by the okurigana the row's stem has too (収め方 / 納め: 収 -> 納)
                        while (ts < t.size() && isKanjiCh(t[ts])) ++ts;
                        size_t sk = 0;
                        while (sk < stemS.size() && isKanjiCh(stemS[sk])) ++sk;
                        if (ts >= t.size() || !isHiraCh(t[ts]) || sk == 0 ||
                            t.compare(ts, stemS.size() - sk, stemS, sk, stemS.size() - sk) != 0) ts = 0;
                        else stemS.resize(sk);
                    }
                    if (ts > 0 && t.compare(0, ts, stemS) != 0) {
                        t = stemS + t.substr(ts);
                        changed = true;
                    }
                }
            }
        }
        // 512. <noun>が + …すぎて + a negative potential (写真が大きすぎて|おくれない): the noun the potential is said of is the
        //      object of the verb (写真を送る), so the collocation rows of <noun> + を decide its spelling (送れない, not
        //      遅れない; a row for the potential itself, 写真 + 送れ).
        if ((bits & 512) && statTuning.useCollocations && left.size() >= 5 &&
            (left.compare(left.size() - 3, 3, L"すぎて") == 0 || left.compare(left.size() - 3, 3, L"過ぎて") == 0)) {
            const size_t ga = left.rfind(L'が');
            const size_t re = reading.find(L'れ');
            const std::wstring_view neg = re == std::wstring::npos ? std::wstring_view() : std::wstring_view(reading).substr(re + 1);
            size_t kn = 0;
            while (kn < t.size() && isKanjiCh(t[kn])) ++kn;
            if (ga != std::wstring::npos && ga >= 1 && left.size() - ga <= 8 && (isKanjiCh(left[ga - 1]) || isKataCh(left[ga - 1])) &&
                re >= 1 && re <= 3 && (neg.substr(0, 2) == L"ない" || neg.substr(0, 2) == L"ませ" || neg.substr(0, 2) == L"なか" ||
                                       neg.substr(0, 2) == L"なく" || neg.substr(0, 1) == L"ず") &&
                (kn == 0 ? t == reading : t.compare(kn, std::wstring::npos, reading, re, std::wstring::npos) == 0)) {
                std::wstring want;
                size_t lemRest = 0;
                if (CollocationTable::Get().DecideSecond(left.substr(0, ga) + L"を", reading, want, &lemRest, true, nullptr) &&
                    lemRest > 0 && lemRest < want.size()) {
                    size_t wk = 0;
                    while (wk < want.size() && isKanjiCh(want[wk])) ++wk;
                    // the same okurigana from れ on, another Kanji (or the Kana reading before)
                    if (wk > 0 && want.compare(wk, std::wstring::npos, reading, re, std::wstring::npos) == 0 &&
                        (kn == 0 || t.compare(0, kn, want, 0, wk) != 0)) {
                        t = want;
                        changed = true;
                    }
                }
            }
        }        // 1024. A noun + particle + a verb left in Kana inside one clause (動画にとっておいた, [選挙ポスター]がはられた): the
        //       collocation table's lemma rows decide the verb as G41 does across clauses. A passive takes the object
        //       with が: the rows for を hold then. After に, a te-form only before a subsidiary verb (動画にとっておいた;
        //       写真にとっても is にとって).
        if ((bits & 1024) && statTuning.useCollocations) {
            size_t ns = 0;
            while (ns < t.size() && (isKanjiCh(t[ns]) || isKataCh(t[ns]))) ++ns;
            const bool nounBefore = ns >= 2 || (ns == 0 && !left.empty() && (isKanjiCh(left.back()) || isKataCh(left.back())));
            if (nounBefore && ns + 3 <= t.size() && std::wstring_view(L"をにがでへと").find(t[ns]) != std::wstring_view::npos) {
                const std::wstring K = t.substr(ns + 1);
                bool kana = K.size() >= 2;
                for (wchar_t c : K) if (!isHiraCh(c)) { kana = false; break; }
                if (kana && t[ns] == L'に') {
                    const size_t te = K.find_first_of(L"てで");
                    if (te != std::wstring::npos) {
                        static constexpr std::wstring_view kSub[] = {L"お", L"み", L"い", L"もら", L"く", L"あ", L"しま", L"き"};
                        const std::wstring_view after = std::wstring_view(K).substr(te + 1);
                        bool sub = false;
                        for (auto s2 : kSub) if (after.substr(0, s2.size()) == s2) sub = true;
                        if (!sub) kana = false;
                    }
                }
                if (kana && reading.size() >= K.size() && reading.compare(reading.size() - K.size(), K.size(), K) == 0) {
                    const std::wstring ctx = left + t.substr(0, ns + 1);
                    const CollocationTable& ct = CollocationTable::Get();
                    // The row's noun is the shortest end of the noun before the particle that decides the same way; one
                    // inside a longer Katakana word is another word (高齢ドライバーによる is not バー + 寄る).
                    auto decide = [&](const std::wstring& c, std::wstring& w, size_t& lr) {
                        if (!ct.DecideSecond(c, K, w, &lr, true, nullptr) || lr == 0) return false;
                        size_t rs = c.size() - 1;
                        while (rs > 0 && (isKanjiCh(c[rs - 1]) || isKataCh(c[rs - 1]))) --rs;
                        const size_t runLen = c.size() - 1 - rs;
                        for (size_t k = 1; k < runLen; ++k) {
                            std::wstring w2;
                            size_t lr2 = 0;
                            if (!ct.DecideSecond(c.substr(c.size() - 1 - k), K, w2, &lr2, true, nullptr) || w2 != w) continue;
                            const wchar_t a = c[c.size() - 2 - k], b = c[c.size() - 1 - k];
                            return isKataCh(a) != isKataCh(b) || (isKanjiCh(a) && isKanjiCh(b) && k >= 2);
                        }
                        return true;
                    };
                    std::wstring want;
                    size_t lemRest = 0;
                    bool hit = decide(ctx, want, lemRest);
                    if (!hit && t[ns] == L'が') {
                        std::wstring asObject = ctx;
                        asObject.back() = L'を';
                        hit = decide(asObject, want, lemRest) && lemRest >= 2 && lemRest < want.size();
                        if (hit) {
                            const std::wstring_view r = std::wstring_view(want).substr(want.size() - lemRest);
                            hit = std::wstring_view(L"あかさたなはまらわがばぱ").find(r[0]) != std::wstring_view::npos && r[1] == L'れ';
                        }
                    }
                    bool hira = true;
                    for (wchar_t c : want) if (!isHiraCh(c)) hira = false;
                    if (hit && want != K && !hira) {
                        t = t.substr(0, ns + 1) + want;
                        changed = true;
                    }
                }
            }
        }
        // 2048 / 4096 / 8192: more places where the collocation table's lemma rows name the verb of this clause, which G41
        // (PolishTopCandidate) does not reach. Only when the table does not decide the clause as it stands (G41's case).
        if ((bits & (2048 | 4096 | 8192)) && !changed && statTuning.useCollocations && !left.empty()) {
            const CollocationTable& ct = CollocationTable::Get();
            std::wstring w0;
            size_t lr0 = 0;
            // t from position vs on is the verb, now spelled vt; `want` the row's spelling of the same reading. Taken
            // when vt is that reading in Hiragana, or another Kanji with okurigana ending the same (抑え / 押さえ).
            auto applyForm = [&](size_t vs, const std::wstring& want) -> bool {
                const std::wstring vt = t.substr(vs);
                if (want == vt || want.empty()) return false;
                bool wHira = true, vHira = true;
                for (wchar_t c : want) if (!isHiraCh(c)) wHira = false;
                for (wchar_t c : vt) if (!isHiraCh(c)) vHira = false;
                if (wHira) return false;
                if (!vHira) {
                    size_t a = 0, b = 0;
                    while (a < vt.size() && isKanjiCh(vt[a])) ++a;
                    while (b < want.size() && isKanjiCh(want[b])) ++b;
                    if (a == 0 || b == 0 || a == vt.size() || b == want.size()) return false;
                    for (size_t i = a; i < vt.size(); ++i) if (!isHiraCh(vt[i])) return false;
                    for (size_t i = b; i < want.size(); ++i) if (!isHiraCh(want[i])) return false;
                    const std::wstring_view h1 = std::wstring_view(vt).substr(a), h2 = std::wstring_view(want).substr(b);
                    const std::wstring_view lo = h1.size() < h2.size() ? h1 : h2, hi = h1.size() < h2.size() ? h2 : h1;
                    if (hi.substr(hi.size() - lo.size()) != lo || vt.compare(0, a, want, 0, b) == 0) return false;
                    // (okurigana of another length only for a one-Kanji stem on both sides: 抑え / 押さえ, not 診断書 / 診断しょ)
                    if (h1.size() != h2.size() && (a != 1 || b != 1 || hi.size() - lo.size() > 2)) return false;
                }
                t = t.substr(0, vs) + want;
                return true;
            };
            const bool tableDecides = ct.DecideSecond(left, reading, w0, &lr0, false, nullptr);
            // 2048. Across one argument between: <noun>に + <noun>が / を + the verb (表紙に|推しが|のっている = 載る,
            //       お祝いに|何を|おくる = 贈る): each row records one argument of the verb.
            // (not ある: 久しぶりに|電話が|あった is no 会う)
            const bool aru = reading.size() >= 2 && reading[0] == L'あ' && std::wstring_view(L"るっりれろ").find(reading[1]) != std::wstring_view::npos;
            if ((bits & 2048) && !tableDecides && !aru && left.size() >= 4 && (left.back() == L'が' || left.back() == L'を')) {
                const size_t q = left.size() - 1;
                size_t b = q;
                while (b > 0 && q - b < 9 && std::wstring_view(L"はをがにでともへやの、。！？てっ").find(left[b - 1]) == std::wstring_view::npos) --b;
                if (b > 1 && b < q && left[b - 1] == L'に' && (isKanjiCh(left[b - 2]) || isKataCh(left[b - 2]) || isHiraCh(left[b - 2]))) {
                    std::wstring want;
                    size_t lemRest = 0;
                    // (with an object before the verb, not the potential of a five-row verb that takes no object:
                    //  家に|警報器を|つける is not 着ける = can arrive)
                    auto potential = [&]() {
                        size_t k = 0;
                        while (k < want.size() && !isHiraCh(want[k])) ++k;
                        return left.back() == L'を' && k + 1 < want.size() &&
                               std::wstring_view(L"えけげせぜてでねへべぺめれ").find(want[k]) != std::wstring_view::npos &&
                               std::wstring_view(L"るたてなまずれ").find(want[k + 1]) != std::wstring_view::npos;
                    };
                    if (ct.DecideSecond(left.substr(0, b), reading, want, &lemRest, true, nullptr) && lemRest > 0 && !potential() &&
                        applyForm(0, want))
                        changed = true;
                }
            }
            // 4096. After an adverbial at the start of the clause (サイズを|一つあげた = 上げた, 例題を|繰り返しとく = 解く): the
            //       adverbial is the gap the table allows between the particle and the verb.
            const wchar_t lb = left.back();
            // The adverbial is a word of its own in the model's dictionary: a noun, an adverb or a numeral (繰り返し, 一つ),
            // not a verb or adjective stem cut off from its ending (楽し|みたい) and not the prefix お (お|送り).
            auto adverbial = [&](const std::wstring& pr, const std::wstring& ps) {
                uint32_t cnt = 0;
                const AddyStatToken* toks = _mappedStat.Lookup(pr, cnt);
                for (uint32_t q = 0; toks && q < cnt; ++q) {
                    const uint8_t g = _mappedStat.GroupOf(toks[q].lid);
                    if (_mappedStat.Surface(toks[q]) == ps &&
                        (g == MappedStatDict::G_ADVERB || g == MappedStatDict::G_NOUN || g == MappedStatDict::G_NUMBER ||
                         g == MappedStatDict::G_SAHEN || g == MappedStatDict::G_ADV_NOUN)) return true;
                }
                return false;
            };
            if ((bits & 4096) && !changed && !tableDecides && std::wstring_view(L"をにがでへと").find(lb) != std::wstring_view::npos) {
                size_t ke = t.size();
                while (ke > 0 && isHiraCh(t[ke - 1])) --ke;
                size_t ks = ke;
                while (ks > 0 && isKanjiCh(t[ks - 1])) --ks;
                const size_t H = t.size() - ke;
                // (a) the verb in Hiragana: the Hiragana end of the clause, from its shortest end that is a verb form
                for (size_t vs = t.size() >= 2 ? t.size() - 2 : 0; !changed && vs >= 1 && vs >= ke; --vs) {
                    const std::wstring P = t.substr(0, vs);
                    // (an adverbial written with Kanji and ending in Kana, 繰り返し: not a noun of a compound, 爪|とぎ, and
                    //  not Kana alone, お酒に|し|ようか)
                    bool pKanji = false;
                    for (wchar_t c : P) if (isKanjiCh(c) || isKataCh(c)) pKanji = true;
                    if (pKanji && isHiraCh(P.back()) && P.size() <= 4 &&
                        std::wstring_view(L"をにがでへとはものや").find(P.back()) == std::wstring_view::npos &&
                        adverbial(reading.substr(0, reading.size() - (t.size() - vs)), P)) {
                        std::wstring want;
                        size_t lemRest = 0;
                        if (ct.DecideSecond(left + P, t.substr(vs), want, &lemRest, true, nullptr) && lemRest > 0 && applyForm(vs, want))
                            changed = true;
                    }
                }
                // (b) the verb in Kanji + okurigana after a numeral or adverb ending in Kana (一つ挙げた): the verb's reading
                //     is the reading's end, its Kanji read with one to three kana
                //     (not after a 連用形, Kanji + い / き / し / り / え …: that is the first half of a compound verb, 買い|替える)
                const bool renyo = ks >= 2 && isKanjiCh(t[ks - 2]) &&
                                   std::wstring_view(L"いきぎしじちぢにひびぴみりえけげせぜてでねへべぺめれ").find(t[ks - 1]) != std::wstring_view::npos;
                if (!changed && ks > 0 && ks < ke && H > 0 && ks <= 4 && isHiraCh(t[ks - 1]) && !renyo &&
                    std::wstring_view(L"をにがでへとはものや").find(t[ks - 1]) == std::wstring_view::npos) {
                    const std::wstring P = t.substr(0, ks);
                    for (size_t L2 = ke - ks; L2 <= 3 * (ke - ks) && !changed; ++L2) {
                        if (H + L2 >= reading.size()) break;
                        const size_t vr = reading.size() - H - L2;
                        if (reading[vr - 1] != P.back() || !adverbial(reading.substr(0, vr), P)) continue;
                        std::wstring want;
                        size_t lemRest = 0;
                        if (ct.DecideSecond(left + P, reading.substr(vr), want, &lemRest, true, nullptr) && lemRest > 0 &&
                            applyForm(ks, want))
                            changed = true;
                    }
                }
            }
            // 8192. A verb stem cut off from its ending by the clause split (コードが|おさえ|られない, 店を|おさえ|なおしました):
            //       the row is read with the next clause, as G41 does for られ / させ, also when the okurigana differs
            //       (抑え / 押さえ) and before the second half of a compound verb.
            //       (Not after a lemma row's own decision, which a notation rule may have undone on purpose: 皮を|むいて.)
            if ((bits & 8192) && !changed && (!tableDecides || (lr0 == 0 && w0 != t)) && !nextReading.empty() && reading.size() >= 2) {
                static constexpr std::wstring_view kGo[] = {L"られ", L"させ", L"なお", L"はじ", L"おわ", L"おえ", L"つづ", L"すぎ",
                    L"わす", L"きれ", L"きっ", L"だし", L"だす", L"だせ"};
                bool go = false;
                for (auto g : kGo) if (std::wstring_view(nextReading).substr(0, g.size()) == g) go = true;
                if (go) {
                    std::wstring want;
                    size_t lemRest = 0;
                    if (ct.DecideSecond(left, reading + nextReading, want, &lemRest, true, nullptr) && lemRest >= nextReading.size() &&
                        want.size() > nextReading.size() && want.compare(want.size() - nextReading.size(), nextReading.size(), nextReading) == 0) {
                        want.resize(want.size() - nextReading.size());
                        if (applyForm(0, want)) changed = true;
                    }
                }
            }
        }
        if (!changed || t == top.text) return;
        // Never undo the notation passes (7.6 - 7.8, run before this one): the change must not touch the part of the
        // clause they rewrote (a verb they left in Kana on purpose).
        if (!preNotation.empty() && preNotation != top.text) {
            const std::wstring& T = top.text;
            // [a, e): the part of T that differs from o
            auto span = [&](const std::wstring& o, size_t& a, size_t& e) {
                a = 0;
                while (a < T.size() && a < o.size() && T[a] == o[a]) ++a;
                size_t s = 0;
                while (s < T.size() - a && s < o.size() - a && T[T.size() - 1 - s] == o[o.size() - 1 - s]) ++s;
                e = T.size() - s;
            };
            size_t na = 0, ne = 0, ma = 0, me = 0;
            span(preNotation, na, ne);
            span(t, ma, me);
            bool clash;
            if (ma == me) clash = na < ma && ma < ne;
            else if (na == ne) clash = ma < na && na < me;
            else clash = ma < ne && na < me;
            if (clash) return;
        }
        for (size_t k = 1; k < result.size(); ++k) {
            if (result[k].text != t) continue;
            CandidateItem it = std::move(result[k]);
            result.erase(result.begin() + (std::ptrdiff_t)k);
            result.insert(result.begin(), std::move(it));
            return;
        }
        result.insert(result.begin(), CandidateItem{ t, L"文脈", false, false, false, false });
    }

    // v1.2.9 (seg129 bit 1): may the collocation prefix row "reading br -> spelling bs" stand before the kana `rest` of
    // the clause? Not when bs is a whole noun of the model (地下 for ちか) and `rest` does not start with a word that
    // can follow a noun (particle, auxiliary, suffix, する, a non-inflecting word in Kana, a verb / adjective of 2+
    // kana: 期限|ぎりぎり), unless bs + the first kana of `rest` is itself a model word with that okurigana (近 + く).
    // Rows whose bs is a stem (近, 替え) or not a model noun always pass. (Also the test of 7.11, NounTailBad129.)
    static bool NounRestOk129(const void* ctx, std::wstring_view br, std::wstring_view bs, std::wstring_view rest) {
        const DictionaryEngine* self = static_cast<const DictionaryEngine*>(ctx);
        const MappedStatDict& d = self->_mappedStat;
        if (rest.empty() || bs.empty() || !d.IsOpen()) return true;
        const wchar_t last = bs.back();
        if (!((last >= 0x4E00 && last <= 0x9FFF) || last == L'々')) return true;
        if (!(rest[0] >= 0x3041 && rest[0] <= 0x3096)) return true;
        auto nounG = [](uint8_t g) {
            return g == MappedStatDict::G_NOUN || g == MappedStatDict::G_SAHEN || g == MappedStatDict::G_PROPER ||
                   g == MappedStatDict::G_PRONOUN || g == MappedStatDict::G_ADV_NOUN || g == MappedStatDict::G_NUMBER;
        };
        uint32_t cnt = 0;
        const AddyStatToken* toks = d.Lookup(br, cnt);
        bool noun = false;
        for (uint32_t k = 0; k < cnt; ++k) {
            if (d.Surface(toks[k]) != bs) continue;
            if (nounG(d.GroupOf(toks[k].lid))) noun = true;
            else return true; // the same spelling is also a stem / another kind of word here
        }
        if (!noun) return true;
        // bs + kana of the rest is a word of its own (with okurigana)
        for (size_t k = 1; k <= rest.size() && k <= 4; ++k) {
            std::wstring r(br); r.append(rest.substr(0, k));
            std::wstring s(bs); s.append(rest.substr(0, k));
            const AddyStatToken* t2 = d.Lookup(r, cnt);
            for (uint32_t q = 0; q < cnt; ++q) if (d.Surface(t2[q]) == s) return true;
        }
        // the rest starts with a word written in Kana that is not a mere ending (particle, auxiliary, suffix, する, or a
        // content word of its own: 期限|ぎりぎり), not 動詞,非自立 く / 形容詞,非自立 and the like
        for (size_t k = 1; k <= rest.size() && k <= 6; ++k) {
            const AddyStatToken* t2 = d.Lookup(rest.substr(0, k), cnt);
            for (uint32_t q = 0; q < cnt; ++q) {
                if (d.Surface(t2[q]) != rest.substr(0, k)) continue; // in Kana as typed
                const uint16_t lid = t2[q].lid;
                const uint8_t g = d.GroupOf(lid);
                if (g == MappedStatDict::G_PARTICLE || g == MappedStatDict::G_AUX || g == MappedStatDict::G_NOUN_SUFFIX ||
                    (lid >= 620 && lid <= 638) || g == MappedStatDict::G_NOUN || g == MappedStatDict::G_SAHEN ||
                    g == MappedStatDict::G_ADVERB || g == MappedStatDict::G_NA_ADJ || g == MappedStatDict::G_PRONOUN ||
                    g == MappedStatDict::G_ADV_NOUN || g == MappedStatDict::G_ADNOMINAL || g == MappedStatDict::G_CONJ ||
                    g == MappedStatDict::G_INTERJ || g == MappedStatDict::G_PREFIX ||
                    (k >= 2 && (g == MappedStatDict::G_VERB || g == MappedStatDict::G_ADJ)))
                    return true;
            }
        }
        return false;
    }

    // v1.2.9 (seg129 bit 4): `text` (a rendering of the clause `reading`) is [Hiragana as typed] + a Kanji run + a
    // Hiragana tail, the Kanji run is a whole noun of the model at its reading, and the tail cannot follow it
    // (NounRestOk129 false): 地下くの for ちかくの.
    bool NounTailBad129(const std::wstring& reading, const std::wstring& text) const {
        auto isK = [](wchar_t c) { return (c >= 0x4E00 && c <= 0x9FFF) || c == L'々'; };
        auto isH = [](wchar_t c) { return c >= 0x3041 && c <= 0x3096; };
        size_t e = text.size();
        while (e > 0 && isH(text[e - 1])) --e;
        if (e == text.size() || e == 0 || !isK(text[e - 1])) return false;
        size_t s = e;
        while (s > 0 && isK(text[s - 1])) --s;
        for (size_t q = 0; q < s; ++q) if (!isH(text[q])) return false;
        const size_t tail = text.size() - e;
        if (reading.size() <= s + tail || reading.compare(0, s, text, 0, s) != 0 ||
            reading.compare(reading.size() - tail, tail, text, e, tail) != 0) return false;
        const std::wstring br = reading.substr(s, reading.size() - tail - s);
        return !NounRestOk129(this, br, std::wstring_view(text).substr(s, e - s), std::wstring_view(text).substr(e));
    }

    // v1.2.9 (ADDY_TUNE vsense129, a sum of bits, default all; 0 = v1.2.8): verb homophones decided by the kind of noun
    // the verb takes and the sentence pattern (VerbSense.h). Like ApplyVerb128b, it never undoes the notation passes.
    void ApplyVerbSense129(const std::wstring& reading, const std::wstring& prevContext,
                           std::vector<CandidateItem>& result, const std::wstring& preNotation) const {
        if (result.empty() || reading.size() < 2) return;
        const int bits = Tune(L"vsense129", 0x1FFFFFF);
        if (bits == 0) return;
        if (!_mappedStat.IsOpen()) return; // v1.2.9: without the statistical model the engine stays v1.2.0
        for (wchar_t c : reading) if (!((c >= 0x3041 && c <= 0x3096) || c == L'ー')) return;
        const CandidateItem& top = result[0];
        if (top.isUserWord || top.isAutoEnglish || top.annotation == L"学習" || top.annotation == L"連想学習") return;
        std::wstring left = prevContext, right;
        if (!_clauseHints.empty() && GetTickCount64() - _clauseHintsTick < 120000) {
            for (size_t k = 0; k < _clauseList.size(); ++k) {
                if (!ThisClause134(k, reading)) continue;
                auto hint = [&](size_t j) -> std::wstring {
                    if (const auto* h = HintAt134(j)) return *h;
                    return _clauseList[j];
                };
                std::wstring wide;
                for (size_t j = 0; j + 1 < k; ++j) wide += hint(j);
                left = wide + prevContext;
                for (size_t j = k + 1; j < _clauseList.size(); ++j) right += hint(j);
                break;
            }
        }
        std::wstring t;
        const vsense::Input in{ reading, top.text, left, right, bits };
        if (!vsense::Decide(in, t) || t == top.text) return;
        if (!preNotation.empty() && preNotation != top.text) {
            const std::wstring& T = top.text;
            auto span = [&](const std::wstring& o, size_t& a, size_t& e) {
                a = 0;
                while (a < T.size() && a < o.size() && T[a] == o[a]) ++a;
                size_t s = 0;
                while (s < T.size() - a && s < o.size() - a && T[T.size() - 1 - s] == o[o.size() - 1 - s]) ++s;
                e = T.size() - s;
            };
            size_t na = 0, ne = 0, ma = 0, me = 0;
            span(preNotation, na, ne);
            span(t, ma, me);
            bool clash;
            if (ma == me) clash = na < ma && ma < ne;
            else if (na == ne) clash = ma < na && na < me;
            else clash = ma < ne && na < me;
            if (clash) return;
        }
        for (size_t k = 1; k < result.size(); ++k) {
            if (result[k].text != t) continue;
            CandidateItem it = std::move(result[k]);
            result.erase(result.begin() + (std::ptrdiff_t)k);
            result.insert(result.begin(), std::move(it));
            return;
        }
        result.insert(result.begin(), CandidateItem{ t, L"文脈", false, false, false, false });
    }

    // v1.2.10 (ADDY_TUNE kata1210, a sum of bits, default all; 0 = v1.2.9): Katakana, Hiragana or Kanji by the kind of
    // word and by what the sentence is about (KataSense.h): クマ, ツバメ; シカ / 歯科; イチゴ in the field; テンポ / 店舗; ねじ;
    // バタバタする; キャップ|とラベル. Runs after ApplyKata129. Never touches the user's own words and learning or the
    // trending words, and does nothing without the statistical model.
    void ApplyKata1210(const std::wstring& reading, const std::wstring& prevContext, std::vector<CandidateItem>& result) const {
        if (result.empty() || (reading.size() < 2 && reading != L"か") || !_mappedStat.IsOpen()) return; // か: 蚊
        const int bits = Tune(L"kata1210", 255);
        if (bits == 0) return;
        for (wchar_t c : reading) if (!((c >= 0x3041 && c <= 0x3096) || c == L'ー')) return;
        const CandidateItem& top = result[0];
        if (top.text.empty() || top.isUserWord || top.isAutoEnglish || top.annotation == L"学習" || top.annotation == L"連想学習") return;
        if (top.annotation == L"流行・ネット" || top.annotation == L"ネット・動画" || top.annotation == L"日英混合") return;
        std::wstring left = prevContext, right, leftR, rightR;
        if (!_clauseHints.empty() && GetTickCount64() - _clauseHintsTick < 120000) {
            for (size_t k = 0; k < _clauseList.size(); ++k) {
                if (!ThisClause134(k, reading)) continue;
                auto hint = [&](size_t j) -> std::wstring {
                    if (const auto* h = HintAt134(j)) return *h;
                    return _clauseList[j];
                };
                std::wstring wide;
                for (size_t j = 0; j + 1 < k; ++j) wide += hint(j);
                left = wide + prevContext;
                for (size_t j = 0; j < k; ++j) { leftR += _clauseList[j]; leftR += L'|'; }
                for (size_t j = k + 1; j < _clauseList.size(); ++j) { right += hint(j); rightR += _clauseList[j]; rightR += L'|'; }
                break;
            }
        }
        std::wstring t;
        const ksense::Input in{ reading, top.text, left, right, leftR, rightR, bits };
        if (!ksense::Decide(in, t) || t.empty() || t == top.text) return;
        for (size_t k = 1; k < result.size(); ++k) {
            if (result[k].text != t) continue;
            CandidateItem it = std::move(result[k]);
            result.erase(result.begin() + (std::ptrdiff_t)k);
            result.insert(result.begin(), std::move(it));
            return;
        }
        result.insert(result.begin(), CandidateItem{ t, L"表記", false, false, false, false });
    }

    // v1.2.10 (ADDY_TUNE nota1210, a sum of bits, default all; 0 = v1.2.9): Kanji or Hiragana and okurigana by the type of
    // word and the words around it (Notation1210.h). User words, learned candidates and net words are left alone, and
    // nothing is done without the statistical model.
    void ApplyNotation1210(const std::wstring& reading, const std::wstring& prevContext, std::vector<CandidateItem>& result) const {
        if (result.empty() || reading.empty() || !_mappedStat.IsOpen()) return;
        const int bits = Tune(L"nota1210", 0x7fffffff);
        if (bits == 0) return;
        const CandidateItem& top = result[0];
        if (top.isUserWord || top.isAutoEnglish || top.annotation == L"学習" || top.annotation == L"連想学習") return;
        if (top.annotation == L"流行・ネット" || top.annotation == L"ネット・動画" || top.annotation == L"日英混合") return;
        std::wstring left = prevContext, prevRd, right, rightRd;
        if (!_clauseHints.empty() && GetTickCount64() - _clauseHintsTick < 120000) {
            for (size_t k = 0; k < _clauseList.size(); ++k) {
                if (!ThisClause134(k, reading)) continue;
                auto hint = [&](size_t j) -> const std::wstring& {
                    if (const auto* h = HintAt134(j)) return *h;
                    return _clauseList[j];
                };
                std::wstring wide;
                for (size_t j = 0; j + 1 < k; ++j) wide += hint(j);
                left = wide + prevContext;
                if (k > 0) prevRd = _clauseList[k - 1];
                for (size_t j = k + 1; j < _clauseList.size(); ++j) { right += hint(j); rightRd += _clauseList[j]; }
                break;
            }
        }
        std::wstring t;
        const nota1210::Input in{ reading, top.text, left, prevContext, prevRd, right, rightRd, _mappedStat, &IsJouyouKanji129, bits,
                                  Tune(L"nota1210vg", -700), Tune(L"nota1210mx", 1310) };
        if (!nota1210::Rewrite(in, t)) return;
        for (size_t k = 1; k < result.size(); ++k) {
            if (result[k].text != t) continue;
            CandidateItem it = std::move(result[k]);
            result.erase(result.begin() + (std::ptrdiff_t)k);
            result.insert(result.begin(), std::move(it));
            return;
        }
        result.insert(result.begin(), CandidateItem{ t, L"表記", false, false, false, false });
    }

    // v1.2.10 (ADDY_TUNE topic1210, a sum of bits, default all; 0 = v1.2.9): nouns of one reading told apart by weighing
    // the whole sentence (HomoNoun.h: how common each spelling is, the words around it, the grammar, the topic).
    //   1 = switch on evidence for another spelling, 2 = on its commonness alone (a rare spelling without evidence),
    //   4 = inside compounds (工期|短縮, 役員|選考), 8 = a na-adjective takes no が / を (申告が), 16 = Kana for a noun
    //   (しないで -> 市内で at the start of a sentence).
    // Runs after every other pass. A collocation row that joins the current rendering to its neighbour, or an earlier pass
    // that departed from the sentence conversion, is evidence for it.
    void ApplyHomoNoun1210(const std::wstring& reading, const std::wstring& prevContext, std::vector<CandidateItem>& result) const {
        const int bits = Tune(L"topic1210", 31);
        if (bits == 0 || result.empty() || reading.size() < 2 || !_mappedStat.IsOpen()) return;
        const CandidateItem& top = result[0];
        if (top.isUserWord || top.isAutoEnglish || top.annotation == L"学習" || top.annotation == L"連想学習") return;
        if (top.annotation == L"流行・ネット" || top.annotation == L"ネット・動画" || top.annotation == L"日英混合") return;
        if (_clauseHints.empty() || _clauseList.empty() || GetTickCount64() - _clauseHintsTick >= 120000) return;
        for (wchar_t c : reading) if (!((c >= 0x3041 && c <= 0x3096) || c == L'ー')) return;
        if (!_numClauses.empty() && _numClauses.count(reading)) return; // (a numeral phrase is final)
        size_t self = _clauseList.size();
        for (size_t k = 0; k < _clauseList.size(); ++k) if (ThisClause134(k, reading)) { self = k; break; }
        if (self >= _clauseList.size()) return;
        auto hintOf = [&](size_t j) -> const std::wstring& {
            if (const auto* h = HintAt134(j); h && !h->empty()) return *h;
            return _clauseList[j];
        };
        std::wstring prev, prevR, next, nextR, near1, nextClause, nextClauseR;
        size_t words = 0;
        for (size_t k = 0; k < _clauseList.size(); ++k) {
            if (_clauseList[k].size() > 1 || (_clauseList[k][0] >= 0x3041 && _clauseList[k][0] <= 0x9FFF)) ++words;
            if (k == self) continue;
            const std::wstring& s = (k + 1 == self && !prevContext.empty()) ? prevContext : hintOf(k);
            if (k < self) { prev += s; prevR += _clauseList[k]; }
            else { next += s; nextR += _clauseList[k]; }
            if (k + 1 == self || k == self + 1) { near1 += L'|'; near1 += s; }
            if (k == self + 1) { nextClause = s; nextClauseR = _clauseList[k]; }
        }
        // What the collocation table says about this clause and its neighbours (the options were set by PolishTopCandidate).
        int keep = 0;
        std::wstring want;
        if (statTuning.useCollocations) {
            const CollocationTable& ct = CollocationTable::Get();
            std::wstring w1, w2;
            size_t lemRest = 0, brLen = 0;
            bool light = false, other = true;
            const bool second = !prevContext.empty() && ct.DecideSecond(prevContext, reading, w1, &lemRest, false, &prevR, &brLen);
            const bool first = !nextClauseR.empty() && ct.DecideFirst(reading, nextClauseR, w2, &light, &other);
            if ((second && w1 == top.text) || (first && w2 == top.text && !light)) keep += Tune(L"topicKeep1210", 6);
            else if (second && w1 != top.text) want = w1;
            else if (first && w2 != top.text && !light) want = w2;
        }
        if (hintOf(self) != top.text) keep += Tune(L"topicPass1210", 3);
        homonoun::Options opt;
        opt.bits = bits;
        opt.margin = Tune(L"topicMargin1210", 2);
        opt.adjacent = Tune(L"topicAdj1210", 6);
        const homonoun::KnownFn known = [this](const std::wstring& r, const std::wstring& s, bool main) {
            for (const MappedJpDict* d : {&_mappedJp, &_mappedNet, &_mappedExtra}) {
                if (main) break;
                std::vector<MappedCandEntry> v;
                if (d->IsOpen() && d->Lookup(r, v, 32))
                    for (const auto& e : v) if (e.text == s) return true;
            }
            uint32_t cnt = 0;
            const AddyStatToken* toks = _mappedStat.Lookup(r, cnt);
            for (uint32_t i = 0; toks && i < cnt; ++i) {
                if (_mappedStat.Surface(toks[i]) != s) continue;
                const uint8_t g = _mappedStat.GroupOf(toks[i].lid);
                if (!main || g == MappedStatDict::G_NOUN || g == MappedStatDict::G_SAHEN || g == MappedStatDict::G_NA_ADJ ||
                    g == MappedStatDict::G_ADV_NOUN || g == MappedStatDict::G_PROPER) return true;
            }
            return false;
        };
        const homonoun::Input in{ reading, top.text, prev, prevR, next, nextR, near1, nextClause, nextClauseR, words <= 1, keep, want };
        std::wstring t, why;
        if (!homonoun::Table::Get().Decide(in, opt, &known, t, gTopicTrace ? &why : nullptr) || t == top.text || t.empty()) return;
        if (gTopicTrace) *gTopicTrace += L"[7.13] " + top.text + L"→" + t + L" (" + why + L") ";
        for (size_t k = 1; k < result.size(); ++k) {
            if (result[k].text != t) continue;
            CandidateItem it = std::move(result[k]);
            result.erase(result.begin() + (std::ptrdiff_t)k);
            result.insert(result.begin(), std::move(it));
            return;
        }
        result.insert(result.begin(), CandidateItem{ t, L"文脈", false, false, false, false });
    }

    // v1.2.10 (ADDY_TUNE verb1210, a sum of bits, default all; 0 = v1.2.9): more verb homophones, by the nouns, the cue
    // words and the sentence patterns of VerbSense.h (Decide1210). Same guards as ApplyVerbSense129; the clauses
    // around the verb are passed one by one, so that an argument further away can be read.
    void ApplyVerbSense1210(const std::wstring& reading, const std::wstring& prevContext,
                            std::vector<CandidateItem>& result, const std::wstring& preNotation) const {
        if (result.empty() || reading.size() < 2) return;
        const int bits = Tune(L"verb1210", 0xFFFF);
        if (bits == 0) return;
        if (!_mappedStat.IsOpen()) return; // without the statistical model the engine stays v1.2.0
        for (wchar_t c : reading) if (!((c >= 0x3041 && c <= 0x3096) || c == L'ー')) return;
        const CandidateItem& top = result[0];
        if (top.isUserWord || top.isAutoEnglish || top.annotation == L"学習" || top.annotation == L"連想学習") return;
        if (top.annotation.find(L"流行") != std::wstring::npos || top.annotation.find(L"ネット・動画") != std::wstring::npos ||
            top.annotation.find(L"日英混合") != std::wstring::npos) return;
        std::vector<std::wstring> left, right;
        if (!_clauseHints.empty() && GetTickCount64() - _clauseHintsTick < 120000) {
            for (size_t k = 0; k < _clauseList.size(); ++k) {
                if (!ThisClause134(k, reading)) continue;
                auto hint = [&](size_t j) -> std::wstring {
                    if (const auto* h = HintAt134(j)) return *h;
                    return _clauseList[j];
                };
                for (size_t j = 0; j + 1 < k; ++j) left.push_back(hint(j));
                for (size_t j = k + 1; j < _clauseList.size(); ++j) right.push_back(hint(j));
                break;
            }
        }
        if (!prevContext.empty()) left.push_back(prevContext);
        std::wstring t;
        const vsense::v1210::Input1210 in{ reading, top.text, left, right, bits };
        if (!vsense::v1210::Decide1210(in, t) || t == top.text) return;
        if (!preNotation.empty() && preNotation != top.text) {
            const std::wstring& T = top.text;
            auto span = [&](const std::wstring& o, size_t& a, size_t& e) {
                a = 0;
                while (a < T.size() && a < o.size() && T[a] == o[a]) ++a;
                size_t s = 0;
                while (s < T.size() - a && s < o.size() - a && T[T.size() - 1 - s] == o[o.size() - 1 - s]) ++s;
                e = T.size() - s;
            };
            size_t na = 0, ne = 0, ma = 0, me = 0;
            span(preNotation, na, ne);
            span(t, ma, me);
            bool clash;
            if (ma == me) clash = na < ma && ma < ne;
            else if (na == ne) clash = ma < na && na < me;
            else clash = ma < ne && na < me;
            // preNotation is the text before 7.6, and the verb passes 7.10 / 7.10b run in between. What was left or put in Kana
            // is a matter of notation and stays; where Kanji stands now, the choice of the homophone may be revised
            // (体の|ゆがみを|治して -> 直して).
            if (clash) {
                bool kanji = false;
                for (size_t k = na; k < ne && k < T.size(); ++k) if (vsense::IsK(T[k])) kanji = true;
                if (!kanji) return;
            }
        }
        for (size_t k = 1; k < result.size(); ++k) {
            if (result[k].text != t) continue;
            CandidateItem it = std::move(result[k]);
            result.erase(result.begin() + (std::ptrdiff_t)k);
            result.insert(result.begin(), std::move(it));
            return;
        }
        result.insert(result.begin(), CandidateItem{ t, L"文脈", false, false, false, false });
    }

    // v1.2.10 (ADDY_TUNE noun1210, a sum of bits, default all; 0 = v1.2.9): one-Kanji nouns (市 / 死, 県 / 件 / 券, 歯 / 刃 ...)
    // and one-Kanji noun suffixes (課, 機, 表, 屋, 用, 宛て ...) decided by the words around them (NounSense.h).
    void ApplyNounSense1210(const std::wstring& reading, const std::wstring& prevContext,
                            std::vector<CandidateItem>& result) const {
        if (result.empty() || reading.empty()) return;
        const int bits = Tune(L"noun1210", 1023);
        if (bits == 0) return;
        if (!_mappedStat.IsOpen()) return; // without the statistical model the engine stays v1.2.0
        for (wchar_t c : reading) if (!((c >= 0x3041 && c <= 0x3096) || c == L'ー')) return;
        const CandidateItem& top = result[0];
        if (top.isUserWord || top.isAutoEnglish || top.annotation == L"学習" || top.annotation == L"連想学習" ||
            top.annotation == L"流行・ネット" || top.annotation == L"ネット・動画" || top.annotation == L"日英混合") return;
        std::wstring left = prevContext, right;
        std::vector<std::wstring> later;
        if (!_clauseHints.empty() && GetTickCount64() - _clauseHintsTick < 120000) {
            for (size_t k = 0; k < _clauseList.size(); ++k) {
                if (!ThisClause134(k, reading)) continue;
                auto hint = [&](size_t j) -> std::wstring {
                    if (const auto* h = HintAt134(j)) return *h;
                    return _clauseList[j];
                };
                std::wstring wide;
                for (size_t j = 0; j + 1 < k; ++j) wide += hint(j);
                left = wide + prevContext;
                for (size_t j = k + 1; j < _clauseList.size(); ++j) { right += hint(j); later.push_back(_clauseList[j]); }
                break;
            }
        }
        std::wstring t;
        const std::function<bool(const std::wstring&, const std::wstring&)> isWord =
            [this](const std::wstring& r, const std::wstring& w) {
                uint32_t cnt = 0;
                const AddyStatToken* t = _mappedStat.Lookup(r, cnt);
                for (uint32_t i = 0; i < cnt; ++i) if (_mappedStat.Surface(t[i]) == w) return true;
                return false;
            };
        const nsense::Input in{ reading, top.text, left, right, later, bits, isWord };
        if (!nsense::Decide(in, t) || t == top.text || t.empty()) return;
        for (size_t k = 1; k < result.size(); ++k) {
            if (result[k].text != t) continue;
            CandidateItem it = std::move(result[k]);
            result.erase(result.begin() + (std::ptrdiff_t)k);
            result.insert(result.begin(), std::move(it));
            return;
        }
        result.insert(result.begin(), CandidateItem{ t, L"文脈", false, false, false, false });
    }

    // v1.2.10 (ADDY_TUNE digit1210, bits; 0 = as v1.2.9): numbers typed with the digit keys (3じに, 4がつから).
    //   1 = a clause with digits takes the text the whole-sentence conversion gave it, like a clause in Kana does.
    //   2 = the rules of NumberPhrase.h choose its counter (3がいに: 3階に, 2かい: 2階 or 2回, 1けん: 1軒 or 1件).
    //   4 = the rules for the other clauses see the number as Kanji (1歳半 as 一歳半, パンを2枚 as 二枚), as when it was typed in Kana.
    // PolishTopCandidate() leaves such clauses alone, so until v1.2.9 the first candidate was always the counter list of
    // TryConvertMixedDigitJapanese() plus a word-by-word conversion of the rest (3回目野, 6割デシタ, 7時はんに).
    bool Digit1210(int bit) const { return _mappedStat.IsOpen() && (Tune(L"digit1210", 0x7fffffff) & bit) != 0; }
    std::vector<AddyNum::Phrase> NumberPhrases(const std::wstring& reading, bool suffixes) const {
        if (Digit1210(2) && ContainsAnyDigit(reading)) return AddyNum::FindTypedPhrases(reading, suffixes);
        std::vector<AddyNum::Phrase> v = AddyNum::FindNumberPhrases(reading);
        if (suffixes && !v.empty()) AddyNum::AttachQuantitySuffixes(reading, v);
        return v;
    }
    // The hints of the clauses with digits go to _digitHints; the other clauses find the number written with Kanji.
    void KeepDigitHints1210(const std::wstring& reading) {
        _digitHints.clear();
        if (!Digit1210(4) || !ContainsAnyDigit(reading)) return;
        for (auto& h : _clauseHints) {
            if (!ContainsAnyDigit(h.first)) continue;
            _digitHints.push_back(h);
            h.second = AddyUsageTable::Numerals(h.second);
        }
    }
    void ApplyDigitHint1210(const std::wstring& reading, std::vector<CandidateItem>& result) const {
        if (result.empty() || !Digit1210(1) || !ContainsAnyDigit(reading)) return;
        const CandidateItem& top = result[0];
        if (top.isUserWord || top.isAutoEnglish || top.annotation == L"学習" || top.annotation == L"連想学習") return;
        if (_clauseHints.empty() || GetTickCount64() - _clauseHintsTick >= 120000) return;
        const std::wstring* hint = CurrentHint134(reading, Digit1210(4));
        if (!hint || hint->empty() || *hint == top.text || *hint == reading) return;
        size_t k = 1;
        while (k < result.size() && result[k].text != *hint) ++k;
        CandidateItem it = k < result.size() ? std::move(result[k]) : CandidateItem{ *hint, L"文脈", false, false, false, false };
        if (k < result.size()) result.erase(result.begin() + (std::ptrdiff_t)k);
        result.insert(result.begin(), std::move(it));
    }

    // v1.3.1 (ADDY_TUNE thru131, 0 = off): じゅう after a typed 1日, 1年, 1晩 or a number of hours is 中 (1日|中, 24時間|中): the number and its
    // unit are a clause of their own, and what is left is じゅう or 十 for the model.
    void ApplyThru131(const std::wstring& reading, const std::wstring& prevContext, std::vector<CandidateItem>& result) const {
        if (result.empty() || prevContext.size() < 2 || reading.compare(0, 3, L"じゅう") != 0 || !Tune(L"thru131", 1)) return;
        const CandidateItem& top = result[0];
        if (top.isUserWord || top.isLearned || top.isAutoEnglish || top.annotation == L"学習" || top.annotation == L"連想学習") return;
        const size_t n = prevContext.size();
        const auto digit = [&](size_t i) { return (prevContext[i] >= L'0' && prevContext[i] <= L'9') || (prevContext[i] >= L'０' && prevContext[i] <= L'９'); };
        const wchar_t unit = prevContext[n - 1];
        if (unit == L'日' || unit == L'年' || unit == L'晩') {
            if ((prevContext[n - 2] != L'1' && prevContext[n - 2] != L'１') || (n >= 3 && (digit(n - 3) || prevContext[n - 3] == L'月'))) return;
        } else if (!(n >= 3 && unit == L'間' && prevContext[n - 2] == L'時' && digit(n - 3))) return;
        const std::wstring& t = top.text;
        std::wstring want;
        if (reading.size() == 3 || (reading.size() == 4 && std::wstring_view(L"にのはもをでとが").find(reading[3]) != std::wstring_view::npos)) want = L"中" + reading.substr(3);
        else if (t.compare(0, 3, L"じゅう") == 0) want = L"中" + t.substr(3);
        else if (t.size() >= 2 && std::wstring_view(L"十住銃獣柔汁渋").find(t[0]) != std::wstring_view::npos &&
                 std::wstring_view(L"一二三四五六七八九十百千万億時日月年分秒円人個枚本台回番歳点件名度位匹頭杯泊食着足曲巻行列組箱袋通社字倍割代").find(t[1]) == std::wstring_view::npos) want = L"中" + t.substr(1);
        if (want.empty() || want == t) return;
        size_t k = 1;
        while (k < result.size() && result[k].text != want) ++k;
        CandidateItem it = k < result.size() ? std::move(result[k]) : CandidateItem{ want, L"文脈", false, false, false, false };
        if (k < result.size()) result.erase(result.begin() + (std::ptrdiff_t)k);
        result.insert(result.begin(), std::move(it));
    }

    void PolishTopCandidate(const std::wstring& reading, const std::wstring& prevContext,
                            std::vector<CandidateItem>& result, bool useMsIme) const {
        if (result.empty() || reading.empty()) return;
        for (wchar_t c : reading) {
            if (!((c >= 0x3041 && c <= 0x3096) || c == L'ー')) return;
        }
        const CandidateItem& top = result[0];
        if (top.isUserWord || top.isAutoEnglish || top.annotation == L"学習" || top.annotation == L"連想学習") return;
        // v1.2.7 (ADDY_TUNE homo127, default all on): how the collocation table reads particles (Collocation.h).
        {
            const int h = Tune(L"homo127", 8191 & ~128);
            gCollocationOptions.topicTte = (h & 4) != 0;
            gCollocationOptions.honorific = (h & 8) != 0;
            gCollocationOptions.commaAny = (h & 16) != 0;
        }
        // v1.2.8 (ADDY_TUNE homo128, default all on): how the collocation table is applied (Collocation.h, G41).
        const int homo128 = Tune(L"homo128", 8191);
        gCollocationOptions.numeralCounter = (homo128 & 1) != 0;
        gCollocationOptions.explicitParticles = (homo128 & 2) != 0;
        gCollocationOptions.suruLink = (homo128 & 4) != 0;
        gCollocationOptions.starSuru = (homo128 & 8) != 0;
        gCollocationOptions.longestMatch = (homo128 & 16) != 0;
        gCollocationOptions.aruTeiru = (homo128 & 32) != 0;
        gCollocationOptions.verbGap = (homo128 & 128) != 0;
        gCollocationOptions.honorPrefix = (homo128 & 256) != 0;
        gCollocationOptions.okuriVariant = (homo128 & 2048) != 0;
        // v1.2.9 (ADDY_TUNE seg129 bit 1): a prefix row whose second word is a whole noun takes only a rest that can
        // follow a noun (駅の|ちかくの: 地下 + く is no word; 近く is).
        gCollocationOptions.nounRestOk = (Tune(L"seg129", 255) & 1) && _mappedStat.IsOpen() ? &DictionaryEngine::NounRestOk129 : nullptr;
        gCollocationOptions.nounRestCtx = this;
        // v1.2.8 (ADDY_TUNE topic128, default all on): homophones told apart by the topic of the sentence (TopicTable.h).
        const int topic128 = Tune(L"topic128", 255);
        // v1.2.9 (ADDY_TUNE nctx129, default all on; 0 = v1.2.8): nouns told apart by the other words of the sentence.
        //   1 = the topic table with scenes (TopicTable.h kAddyTopics129: office, school, hospital... bags of words)
        //   4 = a clause that is a lone particle (か / と / や) ends the noun before it (かよう|か|すいようで)
        //   8 = a noun that must be followed by a particle may also be followed by する (きょうぎ|した, かんすい|したので)
        //  16 = a weak word (~) keeps the current spelling only in the clause right before or after it
        const int nctx129 = Tune(L"nctx129", 29);
        // v1.2.8 G4 (ADDY_TUNE howto128, default all on): N の + the 連用形 of V + かた is N を V (Collocation.h, G41).
        //   1 = a lemma row for を holds with の before V連用形 + かた (天ぷらの|あげかた), for either word
        //   2 = second word: the 連用形 cut off from its かた clause is read with it (天ぷらの|あげ|かた, 布団の|ほし|かた)
        //   4 = first word: the same for the next clause (LemmaStarts: 缶の|あけ|かた)
        //   8 = a lemma row written in Kana takes no godan potential form (時間が|かかれている is 書かれている)
        const int howto128 = Tune(L"howto128", 15);
        gCollocationOptions.howtoNo = (howto128 & 1) != 0;
        gCollocationOptions.kanaNoPotential = (howto128 & 8) != 0;
        // v1.2.9 P8 (ADDY_TUNE colx129, default all on): 1 = とってもらう is not the adverb とっても (Collocation.h)
        const int colx129 = Tune(L"colx129", 1);
        gCollocationOptions.teMorau = (colx129 & 1) != 0;

        auto promote = [&](size_t idx) {
            if (idx == 0 || idx >= result.size()) return;
            CandidateItem it = std::move(result[idx]);
            result.erase(result.begin() + (std::ptrdiff_t)idx);
            result.insert(result.begin(), std::move(it));
        };
        auto findText = [&](const std::wstring& t) -> size_t {
            for (size_t k = 0; k < result.size(); ++k) if (result[k].text == t) return k;
            return result.size();
        };

        const bool hintsLive = !_clauseHints.empty() && GetTickCount64() - _clauseHintsTick < 120000;
        const std::wstring* hint = nullptr;
        if (hintsLive) {
            hint = CurrentHint134(reading);
        }
        auto promoteOrInsert = [&](const std::wstring& t, const wchar_t* ann) {
            size_t k = findText(t);
            if (k < result.size()) promote(k);
            else result.insert(result.begin(), CandidateItem{ t, ann, false, false, false, false });
        };
        // v1.2.8 (topic128 bit 2): the topic table (TopicTable.h) on a rendering `cur` of this clause. The context is the
        // rest of the sentence as rendered; a word that ends the phrase (秋晴れの|こう|、) may stand without a particle.
        auto topicDecide = [&](const std::wstring& cur, std::wstring& out) -> bool {
            if (!(topic128 & 2) || !hintsLive) return false;
            size_t self = _clauseList.size();
            for (size_t k = 0; k < _clauseList.size(); ++k) if (ThisClause134(k, reading)) { self = k; break; }
            if (self >= _clauseList.size()) return false;
            std::wstring context = prevContext;
            for (size_t k = 0; k < _clauseList.size(); ++k) {
                if (k == self) continue;
                context += L'|';
                bool found = false;
                if (const auto* h = HintAt134(k)) { context += *h; found = true; }
                if (!found) context += _clauseList[k];
            }
            const bool phraseEnd = self + 1 >= _clauseList.size() || _clauseList[self + 1].empty() ||
                                   std::wstring_view(L"、。，．,.！？!?…").find(_clauseList[self + 1][0]) != std::wstring_view::npos ||
                                   ((nctx129 & 4) && _clauseList[self + 1].size() == 1 &&
                                    std::wstring_view(L"かとやもにのへ").find(_clauseList[self + 1][0]) != std::wstring_view::npos);
            // (topic128 bit 8: a compound the dictionary knows is kept: 安全保障, 国民健康保険, 先行研究)
            const TopicTable::KnownFn known = [this](const std::wstring& r, const std::wstring& s) {
                for (const MappedJpDict* d : {&_mappedJp, &_mappedNet, &_mappedExtra}) {
                    std::vector<MappedCandEntry> v;
                    if (d->IsOpen() && d->Lookup(r, v, 32))
                        for (const auto& e : v) if (e.text == s) return true;
                }
                return false;
            };
            std::wstring why;
            // v1.2.9 (nctx129 bit 16): the clauses right before and after this one, where a weak word keeps the spelling
            std::wstring nearCtx;
            for (size_t k = (self > 0 ? self - 1 : 0); k <= self + 1 && k < _clauseList.size(); ++k) {
                if (k == self) continue;
                nearCtx += L'|';
                bool found = false;
                if (const auto* h = HintAt134(k)) { nearCtx += *h; found = true; }
                if (!found) nearCtx += _clauseList[k];
            }
            if (!((nctx129 & 1) ? TopicTable::Get129() : TopicTable::Get()).Decide(reading, cur, context, out, (topic128 & 4) != 0, phraseEnd,
                                          (topic128 & 8) ? &known : nullptr, &why, (nctx129 & 8) != 0,
                                          (nctx129 & 16) ? &nearCtx : nullptr) || out == cur)
                return false;
            if (gTopicTrace) *gTopicTrace += cur + L"→" + out + L" (" + why + L") ";
            return true;
        };
        // v1.2.4: a Kana numeral phrase found by NumberPhrase.h (二時間, 五階に, 十九日から) is final.
        if (hint && !hint->empty() && !_numClauses.empty() && _numClauses.count(reading)) {
            promoteOrInsert(*hint, L"文脈");
            return;
        }
        auto isKanji = [](wchar_t c) { return (c >= 0x4E00 && c <= 0x9FFF) || c == L'々'; };
        auto allKanji = [&](const std::wstring& t) {
            if (t.empty()) return false;
            for (wchar_t c : t) if (!isKanji(c)) return false;
            return true;
        };
        auto endsWith = [](const std::wstring& s, std::wstring_view suf) {
            return s.size() >= suf.size() && std::wstring_view(s).substr(s.size() - suf.size()) == suf;
        };
        const wchar_t prevLast = prevContext.empty() ? 0 : prevContext.back();
        const bool prevNounEnd = prevLast && (isKanji(prevLast) || (prevLast >= 0x30A1 && prevLast <= 0x30FA) || prevLast == L'ー');

        // G. Grammar constraints from the 10,000-sentence simulation. They outrank the sentence hint because they
        //    catch errors MS-IME's whole-sentence conversion itself makes (機能の漫画, 神戸以降, 肉じゃがに使用).
        // G1. A sentence-final volitional / desiderative verb is never a bare noun after a case particle or a
        //     particle-less noun: 一緒に移行 -> 行こう, 肉じゃがに使用 -> しよう, コーラを解体 -> 買いたい.
        {
            bool finalClause = false;
            if (!_clauseList.empty() && hintsLive) {
                size_t idx = _clauseList.size();
                for (size_t k = _clauseList.size(); k-- > 0;) if (ThisClause134(k, reading)) { idx = k; break; }
                if (idx < _clauseList.size()) {
                    finalClause = true;
                    for (size_t k = idx + 1; k < _clauseList.size(); ++k) {
                        const auto& t = _clauseList[k];
                        if (!(t == L"な" || t == L"よ" || t == L"ね" || t == L"か" || t == L"よね" || t == L"？" || t == L"！" ||
                              t == L"、" || t == L"。")) { finalClause = false; break; }
                    }
                }
            }
            bool caseParticle = prevLast == L'を' || prevLast == L'に' || prevLast == L'へ' || prevLast == L'で' ||
                                prevLast == L'と' || prevLast == L'も';
            if (finalClause && (caseParticle || prevNounEnd) && reading.size() >= 3) {
                wchar_t r1 = reading[reading.size() - 2], r2 = reading.back();
                bool volitional = r2 == L'う' && std::wstring_view(L"こよろおそとのぼもごぞ").find(r1) != std::wstring_view::npos;
                bool desire = endsWith(reading, L"たい");
                const std::wstring& eff = (hint && !hint->empty()) ? *hint : top.text;
                if ((volitional || desire) && allKanji(eff)) {
                    std::wstring tail = reading.substr(reading.size() - 2);
                    bool plainOk = reading == L"しよう" || reading == L"しようか" || reading == L"したい";
                    // v1.2.8 (seg128 bit 16): a volitional must be one of a verb the model knows (止そう <- 止す, 行こう <- 行く);
                    // an adjective + そう or a made-up form (良そう, 狭そう, 化のう) is not: 採用|きょうそう is 競争. After a
                    // particle-less noun the bare noun may also be the second half of a compound (開花|予想): there the verb
                    // must be a common one (駅|行こう, 楽|しよう), not 止す.
                    auto verbVolitional = [&](const std::wstring& t) {
                        if (!volitional || !(Tune(L"seg128", 255) & 16) || !_mappedStat.IsOpen() || t.size() < 3) return true;
                        static constexpr std::wstring_view kO = L"こそとのぼもろごおよ", kU = L"くすつぬぶむるぐうる";
                        const size_t o = kO.find(r1);
                        if (o == std::wstring_view::npos) return true;
                        const std::wstring dictReading = reading.substr(0, reading.size() - 2) + kU[o];
                        const std::wstring dictSurface = t.substr(0, t.size() - 2) + kU[o];
                        const int maxCost = caseParticle ? 1 << 30 : Tune(L"g1VerbCost", 3000);
                        uint32_t cnt = 0;
                        const AddyStatToken* toks = _mappedStat.Lookup(dictReading, cnt);
                        for (uint32_t q = 0; q < cnt; ++q) {
                            if (toks[q].lid >= 577 && toks[q].lid <= 856 && _mappedStat.Surface(toks[q]) == dictSurface &&
                                toks[q].cost <= maxCost) return true;
                        }
                        return false;
                    };
                    for (size_t k = 0; k < result.size(); ++k) {
                        const auto& t = result[k].text;
                        if (t == eff || !endsWith(t, tail) || IsPureKatakanaWord(t)) continue;
                        bool hasK = false;
                        for (wchar_t c : t) if (isKanji(c)) { hasK = true; break; }
                        if (hasK && !verbVolitional(t)) continue;
                        if (hasK && volitional && !caseParticle && CuratedOn(8) && _mappedUse.IsOpen()) { // v1.2.10
                            const std::wstring pv = prevContext.size() > 12 ? prevContext.substr(prevContext.size() - 12) : prevContext;
                            if (_mappedUse.Cost(pv + eff, false, false) + 3.0 < _mappedUse.Cost(pv + t, false, false)) continue;
                        }
                        if (hasK ? (!allKanji(t) && t.size() <= reading.size() && t.size() >= 3) : (plainOk && t == reading)) {
                            promote(k); return;
                        }
                    }
                }
            }
        }
        // G2. Sentence-initial きのう(+particle) is the day, not 機能 (MS-IME: 機能の漫画がつまらなかった).
        if (prevContext.empty() && reading.size() >= 3 && reading.compare(0, 3, L"きのう") == 0) {
            std::wstring rest = reading.substr(3);
            if (rest.empty() || rest == L"の" || rest == L"は" || rest == L"から" || rest == L"も" || rest == L"まで") {
                promoteOrInsert(L"昨日" + rest, L"文脈");
                return;
            }
        }
        // G3. Place + に + ついた is arrival: 福岡についた -> 着いた (not について / 付いた).
        if (prevLast == L'に' && prevContext.size() >= 2 && reading.size() >= 3 && reading.compare(0, 2, L"つい") == 0) {
            std::wstring rest = reading.substr(2);
            if (rest[0] == L'た' || rest.compare(0, 2, L"てる") == 0 || rest.compare(0, 3, L"ている") == 0 ||
                rest.compare(0, 3, L"ていま") == 0 || rest.compare(0, 2, L"てた") == 0) {
                promoteOrInsert(L"着い" + rest, L"文脈");
                return;
            }
        }
        // G4. Particle-less "noun + かった" in chat is 買った (時計かった / マフラーかっちゃった).
        if (prevNounEnd && (reading == L"かった" || reading == L"かったよ" || reading == L"かっちゃった" ||
                            reading == L"かいました" || reading == L"かってきた" || reading == L"かいたい")) {
            promoteOrInsert(L"買" + reading.substr(1), L"文脈");
            return;
        }

        // v1.2.8 (ADDY_TUNE verb128, bit sum, default all on): verbs. See the rules marked verb128 below.
        const int verb128 = Tune(L"verb128", 511);
        // G4b. Destination/means + に/へ/で + いく-forms is 行く, not 言う (居酒屋に言ったら / バスで言った), unless the
        //      noun before the particle is a person (先生に言った, 母に言った).
        //      (verb128 bit 1: after a destination に / へ also when only the sentence hint writes 言, the clause's own
        //       #1 being いってた in Kana: 学校に|いってた came out as 言ってた from the hint, which outranks the clause's
        //       own list. Not after で: ニュースで言ってた / 車で行った is for the hint to judge.)
        if ((prevLast == L'に' || prevLast == L'へ' || prevLast == L'で') && prevContext.size() >= 2 && reading.size() >= 2 &&
            reading[0] == L'い' && std::wstring_view(L"っきくけこ").find(reading[1]) != std::wstring_view::npos &&
            !result.empty() && (result[0].text[0] == L'言' ||
                                ((verb128 & 1) && prevLast != L'で' && hint && !hint->empty() && (*hint)[0] == L'言'))) {
            std::wstring noun = prevContext.substr(0, prevContext.size() - 1);
            static constexpr std::wstring_view kPersonTail[] = {
                L"生", L"長", L"輩", L"人", L"親", L"母", L"父", L"兄", L"姉", L"弟", L"妹", L"君", L"様", L"者", L"司",
                L"僚", L"下", L"達", L"さん", L"ちゃん", L"くん", L"氏", L"彼", L"女", L"男", L"子", L"方", L"夫", L"妻",
                L"祖", L"孫", L"娘", L"息", L"手", L"員", L"客", L"師", L"友", L"私", L"僕", L"俺", L"皆", L"みんな", L"誰"};
            bool person = endsWith(noun, L"よう") || endsWith(noun, L"様"); // 電話するように言って (round 2)
            for (auto t : kPersonTail) if (endsWith(noun, t)) { person = true; break; }
            if (!person) {
                const std::wstring want = L"行" + reading.substr(1);
                size_t k = findText(want);
                if (k < result.size()) { promote(k); return; }
                result.insert(result.begin(), CandidateItem{ want, L"文脈", false, false, false, false });
                return;
            }
        }
        // G5. Weather talk: "<time word>は/も あつい..." is 暑い (MS-IME: 春休みは厚かった / 今夜は厚くなるらしい).
        if (reading.size() >= 3 && reading.compare(0, 2, L"あつ") == 0 && prevContext.size() >= 2 &&
            (prevLast == L'は' || prevLast == L'も')) {
            wchar_t n = prevContext[prevContext.size() - 2];
            if (std::wstring_view(L"日週月年夜朝方末後盆晩休").find(n) != std::wstring_view::npos) {
                for (size_t k = 0; k < result.size(); ++k) {
                    if (!result[k].text.empty() && result[k].text[0] == L'暑') {
                        if (k) promote(k);
                        return;
                    }
                }
            }
        }
        // G6. Business honorific ご + する-noun: ご高診を -> ご更新を (only when that spelling is offered).
        if (reading.size() >= 4 && reading[0] == L'ご') {
            static constexpr std::wstring_view kGoNouns[] = {
                L"確認", L"検討", L"更新", L"連絡", L"報告", L"提出", L"送付", L"共有", L"変更", L"調整", L"承認",
                L"対応", L"協力", L"理解", L"参加", L"案内", L"相談", L"返信", L"依頼", L"注文", L"予約", L"利用",
                L"記入", L"了承", L"査収", L"説明", L"指導", L"指摘", L"心配", L"迷惑", L"支援", L"準備", L"修正",
                L"再確認", L"添付", L"手配", L"請求", L"入金", L"送金", L"契約", L"検収", L"回答", L"意見", L"要望"};
            auto goNoun = [&](const std::wstring& t) {
                if (t.size() < 3 || t[0] != L'ご') return false;
                size_t e = 1;
                while (e < t.size() && isKanji(t[e])) ++e;
                std::wstring_view core(t.data() + 1, e - 1);
                for (auto g : kGoNouns) if (core == g) return true;
                return false;
            };
            if (!goNoun(top.text) && !(hint && goNoun(*hint))) {
                for (size_t k = 1; k < result.size(); ++k) {
                    if (goNoun(result[k].text)) { promote(k); return; }
                }
            }
        }

        // ---- round 2 (second 10,000-sentence run, new sentence patterns) ----
        auto startsWith = [](const std::wstring& s, std::wstring_view p) {
            return s.size() >= p.size() && std::wstring_view(s).substr(0, p.size()) == p;
        };
        // Noun before the last particle of the previous context (the particle itself excluded).
        const std::wstring prevNoun = prevContext.size() >= 2 ? prevContext.substr(0, prevContext.size() - 1) : std::wstring();
        auto prevIsPerson = [&]() {
            static constexpr std::wstring_view kPerson[] = {
                L"生", L"長", L"輩", L"人", L"親", L"母", L"父", L"兄", L"姉", L"弟", L"妹", L"君", L"様", L"者", L"司",
                L"僚", L"下", L"達", L"さん", L"ちゃん", L"くん", L"氏", L"彼", L"女", L"男", L"子", L"夫", L"妻",
                L"祖", L"孫", L"娘", L"息", L"員", L"客", L"師", L"友", L"族", L"ども", L"いとこ", L"メイト", L"リーダー",
                L"叔父", L"叔母", L"おじ", L"おば", L"みんな", L"皆"};
            for (auto t : kPerson) if (endsWith(prevNoun, t)) return true;
            return false;
        };
        // G7. Person + に + あう-forms is 会う (同僚に合わなきゃ / 医者にあわなきゃ -> 会わなきゃ).
        if (prevLast == L'に' && !prevNoun.empty() && reading.size() >= 2 && reading[0] == L'あ' &&
            std::wstring_view(L"っいわおえう").find(reading[1]) != std::wstring_view::npos && prevIsPerson()) {
            static constexpr std::wstring_view kAu[] = {
                L"あった", L"あって", L"あう", L"あいたい", L"あいま", L"あおう", L"あわな", L"あえ", L"あいに", L"あったら", L"あわせ"};
            bool verbForm = false;
            for (auto a : kAu) if (startsWith(reading, a)) { verbForm = a != L"あわせ"; break; }
            const std::wstring& eff = (hint && !hint->empty()) ? *hint : top.text;
            if (verbForm && (eff.empty() || eff[0] != L'会')) {
                promoteOrInsert(L"会" + reading.substr(1), L"文脈");
                return;
            }
        }
        // v1.2.10 (curated1210 bit 8) G7b. これで / この道で / ここで + あってる(か) asks whether something is right: 合ってる.
        if (CuratedOn(8) && prevLast == L'で' && startsWith(reading, L"あって")) {
            bool right = false;
            for (std::wstring_view r : { L"あってる", L"あってます", L"あってますか", L"あってますよね", L"あってますでしょうか", L"あっています", L"あっていますか",
                                         L"あっていますよね", L"あってるよ", L"あってるよね", L"あってるかな", L"あってるか", L"あってるの", L"あってるはず", L"あってるはずです" })
                right |= reading == r;
            bool point = false;
            for (std::wstring_view s : { L"これで", L"それで", L"あれで", L"ここで", L"そこで", L"この", L"その", L"あの", L"こちらで", L"こっちで", L"答えで", L"住所で", L"番号で",
                                         L"読み方で", L"やり方で", L"使い方で", L"認識で", L"理解で", L"順番で", L"時間で", L"方向で", L"日程で", L"漢字で", L"名前で" })
                point |= (s.size() == 2 && s != L"これ" ? startsWith(prevContext, s) : endsWith(prevContext, s));
            if (right && point) {
                promoteOrInsert(L"合" + reading.substr(1), L"文脈");
                return;
            }
        }
        // G8. Sentence-initial ついたら / ついた is arrival (着いたら連絡して).
        if (prevContext.empty() && (startsWith(reading, L"ついたら") || reading == L"ついた" || reading == L"ついたよ")) {
            promoteOrInsert(L"着" + reading.substr(1), L"文脈");
            return;
        }
        // G9. "<goods>の" + colour is the colour (時計の城が / カーテンの白 / 自転車の垢が).
        if (prevLast == L'の' && !prevNoun.empty()) {
            static constexpr std::pair<std::wstring_view, std::wstring_view> kColor[] = {
                {L"しろ", L"白"}, {L"くろ", L"黒"}, {L"あか", L"赤"}, {L"あお", L"青"}, {L"ちゃいろ", L"茶色"},
                {L"はいいろ", L"灰色"}, {L"きいろ", L"黄色"}, {L"みどり", L"緑"}, {L"むらさき", L"紫"}};
            static constexpr std::wstring_view kRest[] = {L"", L"が", L"は", L"も", L"に", L"を", L"って", L"で", L"にした", L"がいい"};
            wchar_t pn = prevNoun.back();
            bool goods = (pn >= 0x30A1 && pn <= 0x30FA) || pn == L'ー';
            static constexpr std::wstring_view kGoods[] = {
                L"時計", L"服", L"靴", L"帽子", L"車", L"椅子", L"机", L"傘", L"財布", L"鞄", L"靴下", L"眼鏡", L"本棚",
                L"布団", L"洗濯機", L"冷蔵庫", L"掃除機", L"炊飯器", L"電子レンジ", L"自転車", L"上着", L"手袋", L"水筒"};
            for (auto gd : kGoods) if (endsWith(prevNoun, gd)) { goods = true; break; }
            if (goods) {
                for (const auto& c : kColor) {
                    if (!startsWith(reading, c.first)) continue;
                    std::wstring rest = reading.substr(c.first.size());
                    bool ok = false;
                    for (auto r : kRest) if (rest == r) { ok = true; break; }
                    if (ok) { promoteOrInsert(std::wstring(c.second) + rest, L"文脈"); return; }
                }
            }
        }
        // G10. "Xの" + けん(+particle) in mail is 件 (見積もりの県の内容 -> 見積もりの件の内容).
        if (prevLast == L'の' && prevNoun.size() >= 2 && startsWith(reading, L"けん")) {
            std::wstring rest = reading.substr(2);
            if (rest.empty() || rest == L"の" || rest == L"は" || rest == L"を" || rest == L"で" || rest == L"について" ||
                rest == L"につきまして" || rest == L"に" || rest == L"です") {
                const std::wstring& eff = (hint && !hint->empty()) ? *hint : top.text;
                if (startsWith(eff, L"県")) { // (券, 剣, 圏 are left alone)
                    promoteOrInsert(L"件" + rest, L"文脈");
                    return;
                }
            }
        }
        // G11. A match / tournament + は/、 + かった is 勝った, not 買った (大会は買った).
        //      (verb128 bit 128: the match may stand anywhere earlier in the sentence, as the sentence conversion wrote
        //       it: 試合|、|かった, 日本代表の試合、延長の末に|かって.)
        auto matchBefore = [&]() {
            if (!(verb128 & 128) || !hintsLive) return false;
            std::wstring before;
            for (size_t k = 0; k < _clauseList.size(); ++k) {
                if (ThisClause134(k, reading)) break;
                if (const auto* h = HintAt134(k)) before += *h;
            }
            return before.find(L"試合") != std::wstring::npos || before.find(L"大会") != std::wstring::npos ||
                   before.find(L"勝負") != std::wstring::npos || before.find(L"決勝") != std::wstring::npos;
        };
        if ((prevLast == L'は' || prevLast == L'、' || prevLast == L'に' || prevLast == L'で') &&
            (prevContext.find(L"試合") != std::wstring::npos || prevContext.find(L"大会") != std::wstring::npos ||
             prevContext.find(L"勝負") != std::wstring::npos || prevContext.find(L"決勝") != std::wstring::npos ||
             matchBefore()) &&
            (startsWith(reading, L"かった") || startsWith(reading, L"かちま") || startsWith(reading, L"かてた") ||
             startsWith(reading, L"かてな") || reading == L"かち" || reading == L"かちたい" ||
             ((verb128 & 128) && (prevLast == L'に' || prevLast == L'、') && startsWith(reading, L"かって")))) {
            promoteOrInsert(L"勝" + reading.substr(1), L"文脈");
            return;
        }
        // G14. Rare words MS-IME's whole-sentence conversion prefers over the everyday spelling of the same reading
        //      (イヤホンを好感して, 後輩 -> 交配, 週報 -> 州法, 丈夫そう -> 上部層). Only the word start is swapped.
        {
            static constexpr std::pair<std::wstring_view, std::wstring_view> kRare[] = {
                {L"好感し", L"交換し"}, {L"好感す", L"交換す"}, {L"交配に", L"後輩に"}, {L"交配と", L"後輩と"},
                {L"交配の", L"後輩の"}, {L"交配が", L"後輩が"}, {L"州法", L"週報"}, {L"鋏", L"はさみ"},
                {L"調理機", L"調理器"}, {L"本だな", L"本棚"}, {L"上部層", L"丈夫そう"}, {L"康壮", L"安そう"},
                {L"長先", L"長崎"}, {L"敗者に行", L"歯医者に行"}};
            const std::wstring& eff = (hint && !hint->empty()) ? *hint : top.text;
            for (const auto& p : kRare) {
                if (startsWith(eff, p.first)) {
                    promoteOrInsert(std::wstring(p.second) + eff.substr(p.first.size()), L"文脈");
                    return;
                }
            }
        }
        // G15. "<noun>は/が くらい" at the end of a sentence is 暗い (区役所はくらい / 台湾のほうがくらいよ), never
        //      the particle くらい (which follows a quantity, not は/が).
        if ((prevLast == L'は' || prevLast == L'が') && prevNoun.size() >= 1 &&
            (reading == L"くらい" || reading == L"くらいよ" || reading == L"くらいね" || reading == L"くらいです" ||
             reading == L"くらいな" || startsWith(reading, L"くらかった") || reading == L"くらくて" || reading == L"くらそう")) {
            promoteOrInsert(L"暗" + reading.substr(2), L"文脈");
            return;
        }
        // G13. Non-ambiguous trending word + one particle keeps the trending spelling (いいねを -> 言い値を).
        // (Not right after を: a verb follows there — 洗濯物をたたんで is not 他担で. round 3)
        if (reading.size() >= 4 && prevLast != L'を' &&
            std::wstring_view(L"をがはもにで").find(reading.back()) != std::wstring_view::npos) {
            std::wstring_view key(reading.data(), reading.size() - 1);
            if (const auto* te = AddyTrending::Find(key)) {
                // v1.2.7 (homo127 bit 512): an ordinary Kanji word in that dictionary (強化, 回線) gives way to the
                // collocation table when the word before it names another spelling (正式な|教科に, ガスの|開栓を).
                bool collocSays = false;
                if ((Tune(L"homo127", 8191 & ~128) & 512) && statTuning.useCollocations && _mappedStat.IsOpen() && !prevContext.empty()) {
                    bool kanjiWord = true;
                    for (const wchar_t* p = te->primary; *p && kanjiWord; ++p) kanjiWord = isKanji(*p);
                    std::wstring w;
                    collocSays = kanjiWord && CollocationTable::Get().DecideSecond(prevContext, reading, w) &&
                                 w != std::wstring(te->primary) + reading.back() && w.size() == std::wcslen(te->primary) + 1 &&
                                 w.back() == reading.back();
                }
                if (!te->ambiguous && te->primary && te->primary[0] && !collocSays) {
                    std::wstring want = std::wstring(te->primary) + reading.back();
                    size_t k = findText(want);
                    if (k < result.size()) promote(k);
                    else result.insert(result.begin(), CandidateItem{ want, L"流行・ネット", false, false, false, false });
                    return;
                }
            }
        }
        // G12. Body part + が + はれ… is swelling (足が晴れて -> 腫れて).
        if (prevLast == L'が' && startsWith(reading, L"はれ") && !prevNoun.empty()) {
            static constexpr std::wstring_view kBody[] = {
                L"足", L"顔", L"目", L"喉", L"のど", L"指", L"手", L"膝", L"首", L"腕", L"腹", L"お腹", L"おなか", L"歯茎",
                L"耳", L"肩", L"腰", L"背中", L"胸", L"頬", L"唇", L"まぶた", L"足首", L"手首", L"歯", L"鼻"};
            bool body = false;
            for (auto b : kBody) if (endsWith(prevNoun, b)) { body = true; break; }
            if (body) { promoteOrInsert(L"腫" + reading.substr(1), L"文脈"); return; }
        }

        // ---- round 3 (third 10,000-sentence run: diary, cooking, directions, phone, apologies, times) ----
        {
            const std::wstring& eff = (hint && !hint->empty()) ? *hint : top.text;
            // Reading of the clause after this one in the current Space conversion (empty when unknown / last).
            std::wstring nextClause;
            bool hasNext = false;
            if (!_clauseList.empty() && hintsLive) {
                for (size_t k = 0; k < _clauseList.size(); ++k) {
                    if (!ThisClause134(k, reading)) continue;
                    if (k + 1 < _clauseList.size()) { nextClause = _clauseList[k + 1]; hasNext = true; }
                    break;
                }
            }
            auto nextStarts = [&](std::initializer_list<std::wstring_view> ps) {
                for (auto p : ps) if (startsWith(nextClause, p)) return true;
                return false;
            };
            auto prevHas = [&](std::initializer_list<std::wstring_view> ws) {
                for (auto w : ws) if (prevContext.find(w) != std::wstring::npos) return true;
                return false;
            };
            auto isHira = [](const std::wstring& t) {
                if (t.empty()) return false;
                for (wchar_t c : t) if (!(c >= 0x3041 && c <= 0x3096) && c != L'ー') return false;
                return true;
            };
            auto restIn = [](const std::wstring& rest, std::initializer_list<std::wstring_view> ok) {
                for (auto o : ok) if (rest == o) return true;
                return false;
            };
            // G16. Sentence-initial よる before more clauses is the time of day (よる日記を書いた -> 夜).
            if (prevContext.empty() && hasNext && (reading == L"よる" || reading == L"よるは" || reading == L"よるに" ||
                                                   reading == L"よるも" || reading == L"よるの")) {
                promoteOrInsert(L"夜" + reading.substr(2), L"文脈");
                return;
            }
            // G17. Directions: 交番 / 角 (not 鋼板・降板 / 過度) after "N つ目の / 最初の / 次の" or before a turn.
            {
                bool dirCtx = endsWith(prevContext, L"目の") || endsWith(prevContext, L"最初の") || endsWith(prevContext, L"次の") ||
                              endsWith(prevContext, L"めの") ||
                              nextStarts({L"みぎ", L"ひだり", L"まがっ", L"まがる", L"わたっ", L"まっすぐ", L"となり", L"てまえ", L"むこう", L"すぐ", L"まえ"});
                if (startsWith(reading, L"こうばん") && (startsWith(eff, L"鋼板") || startsWith(eff, L"降板")) &&
                    (dirCtx || nextStarts({L"まえ", L"の"}))) {
                    promoteOrInsert(L"交番" + reading.substr(4), L"文脈");
                    return;
                }
                if (startsWith(reading, L"かど") && startsWith(eff, L"過度") &&
                    (reading == L"かどを" || ((reading == L"かどの" || reading == L"かどに") && dirCtx))) {
                    promoteOrInsert(L"角" + reading.substr(2), L"文脈");
                    return;
                }
            }
            // G18. Cooking: さらに before 盛り付け is 皿に; 痛め/似/上げ after a heat / oil / ingredient context.
            if (reading == L"さらに" && nextStarts({L"もりつけ", L"もる", L"もって", L"もり", L"のせ", L"うつ", L"とりわけ"})) {
                promoteOrInsert(L"皿に", L"文脈");
                return;
            }
            {
                bool cook = prevHas({L"火で", L"油", L"あぶら", L"鍋", L"フライパン", L"先に", L"卵", L"肉", L"野菜", L"ねぎ", L"ネギ",
                                     L"なす", L"茄子", L"にんじん", L"人参", L"キャベツ", L"豆腐", L"きのこ", L"キノコ", L"ピーマン",
                                     L"じゃがいも", L"大根", L"魚", L"玉ねぎ"});
                if (cook && startsWith(reading, L"いため") && startsWith(eff, L"痛め")) {
                    promoteOrInsert(L"炒め" + reading.substr(3), L"文脈"); return;
                }
                if (cook && endsWith(prevContext, L"で") && (startsWith(reading, L"にま") || startsWith(reading, L"にて") ||
                                                              reading == L"にる" || startsWith(reading, L"にこみ")) &&
                    !startsWith(eff, L"煮")) {
                    promoteOrInsert(L"煮" + reading.substr(1), L"文脈"); return;
                }
                if ((endsWith(prevContext, L"油で") || endsWith(prevContext, L"あぶらで")) && startsWith(reading, L"あげ") &&
                    !startsWith(eff, L"揚")) {
                    promoteOrInsert(L"揚" + reading.substr(1), L"文脈"); return;
                }
                if (startsWith(reading, L"あぶら") && isHira(eff) &&
                    restIn(reading.substr(3), {L"で", L"を", L"に", L"が", L"は", L"も"})) {
                    promoteOrInsert(L"油" + reading.substr(3), L"文脈"); return;
                }
            }
            // G19. Verb after を is never the fandom noun 他担 (洗濯物をたたんで -> 他担で).
            if (prevLast == L'を' && startsWith(eff, L"他担") && startsWith(reading, L"たたん")) {
                promoteOrInsert(reading, L"文脈");
                return;
            }
            // G20. Alarm / phone + が + なら… is ringing (目覚ましが奈良なかった -> 鳴らなかった).
            if (prevLast == L'が' && (endsWith(prevNoun, L"目覚まし") || endsWith(prevNoun, L"めざまし") || endsWith(prevNoun, L"アラーム") ||
                                      endsWith(prevNoun, L"電話") || endsWith(prevNoun, L"ベル") || endsWith(prevNoun, L"チャイム") ||
                                      endsWith(prevNoun, L"スマホ") || endsWith(prevNoun, L"携帯")) &&
                (startsWith(reading, L"なら") || startsWith(reading, L"なっ") || startsWith(reading, L"なり") || startsWith(reading, L"なる"))) {
                promoteOrInsert(L"鳴" + reading.substr(1), L"文脈");
                return;
            }
            if (startsWith(reading, L"めざまし") && isHira(eff)) {
                promoteOrInsert(L"目覚まし" + reading.substr(4), L"文脈");
                return;
            }
            // G21. かみを + 切る/伸ばす/染める/洗う is hair (上を切った -> 髪を切った).
            if ((reading == L"かみを" || reading == L"かみは" || reading == L"かみも") &&
                nextStarts({L"きっ", L"きる", L"きり", L"きら", L"のば", L"そめ", L"あらっ", L"あらう", L"かわかし", L"とかし", L"むすん"})) {
                promoteOrInsert(L"髪" + reading.substr(2), L"文脈");
                return;
            }
            // G22. じむ + に/で/へ before going / attending is the gym (事務に行った -> ジムに行った).
            if ((reading == L"じむに" || reading == L"じむで" || reading == L"じむへ") && startsWith(eff, L"事務") &&
                nextStarts({L"いっ", L"いく", L"いき", L"いこ", L"かよ", L"よっ", L"よる"})) {
                promoteOrInsert(L"ジム" + reading.substr(2), L"文脈");
                return;
            }
            // G23. ふろ + particle left in Hiragana is 風呂 (、ふろに入った).
            if (startsWith(reading, L"ふろ") && isHira(eff) && restIn(reading.substr(2), {L"に", L"を", L"は", L"が", L"も", L"で", L"から"})) {
                promoteOrInsert(L"風呂" + reading.substr(2), L"文脈");
                return;
            }
            // G24. Sentence-initial せんぽう (addressing / talking about the other company) is 先方, not 戦法.
            if (prevContext.empty() && startsWith(reading, L"せんぽう") && startsWith(eff, L"戦法") &&
                restIn(reading.substr(4), {L"", L"に", L"は", L"から", L"の", L"、"})) {
                promoteOrInsert(L"先方" + reading.substr(4), L"文脈");
                return;
            }
            // G25. Sentence-initial surname + は/に/と in Katakana (スズキは会議中です) is the family name.
            if (startsWith(eff, L"スズキ") && startsWith(reading, L"すずき") &&
                restIn(reading.substr(3), {L"は", L"に", L"と", L"が", L"さん", L"から"})) {
                promoteOrInsert(L"鈴木" + reading.substr(3), L"文脈");
                return;
            }
            // G26. Humble ております: て/で + おります is never 降ります / 下ります.
            if ((prevLast == L'て' || prevLast == L'で') &&
                (startsWith(reading, L"おりま") || reading == L"おり" || reading == L"おります") &&
                (startsWith(eff, L"降") || startsWith(eff, L"下") || startsWith(eff, L"折") || startsWith(eff, L"織"))) {
                promoteOrInsert(reading, L"文脈");
                return;
            }
            // G27. Clock times: <number>じ(はん) + に/から/まで/ごろ is 〇時 (くじに -> 久慈に, さんじに -> 惨事に).
            {
                static constexpr std::pair<std::wstring_view, std::wstring_view> kNum[] = {
                    {L"じゅういち", L"十一"}, {L"じゅうに", L"十二"}, {L"じゅう", L"十"}, {L"いち", L"一"}, {L"さん", L"三"},
                    {L"よ", L"四"}, {L"ご", L"五"}, {L"ろく", L"六"}, {L"しち", L"七"}, {L"はち", L"八"}, {L"く", L"九"}, {L"に", L"二"}};
                for (const auto& n : kNum) {
                    if (!startsWith(reading, n.first) || reading.size() <= n.first.size() || reading[n.first.size()] != L'じ') continue;
                    std::wstring rest = reading.substr(n.first.size() + 1);
                    bool half = startsWith(rest, L"はん");
                    if (half) rest = rest.substr(2);
                    if (!restIn(rest, {L"に", L"から", L"まで", L"までに", L"ごろ", L"ごろに", L"すぎ", L"すぎに", L"まえ", L"です", L"ちょうど"}) &&
                        !(half && rest.empty())) break;
                    // 惨事になる / 虹にかかる / 誤字に注意: only when nothing after it reads like a predicate of the noun.
                    if (nextStarts({L"なる", L"なっ", L"なり", L"なら", L"ちゅうい", L"かか", L"きづ"}) && !half) break;
                    bool timeCtx = prevContext.empty() || prevLast == L'は' || prevLast == L'、' || prevLast == L'の' ||
                                   prevLast == L'も' || prevHas({L"日", L"週", L"朝", L"夜", L"午後", L"午前", L"今度"});
                    if (!timeCtx) break;
                    std::wstring want = std::wstring(n.second) + L"時" + (half ? L"半" : L"") + rest;
                    if (eff != want && eff.find(L"時") == std::wstring::npos) {
                        promoteOrInsert(want, L"文脈");
                        return;
                    }
                    break;
                }
            }
            // G28. "<time>ごろ / までに" + つき… is arrival (三時ごろつきます -> 着きます).
            if ((endsWith(prevContext, L"ごろ") || endsWith(prevContext, L"頃") || endsWith(prevContext, L"までに")) &&
                (prevContext.find(L"時") != std::wstring::npos || prevContext.find(L"日") != std::wstring::npos ||
                 prevContext == L"ごろ" || prevContext == L"頃") &&
                (startsWith(reading, L"つきま") || reading == L"つく" || startsWith(reading, L"ついた")) &&
                !startsWith(eff, L"着")) {
                promoteOrInsert(L"着" + reading.substr(1), L"文脈");
                return;
            }
            if (startsWith(reading, L"ごろつき") && (endsWith(prevContext, L"時") || endsWith(prevContext, L"半"))) {
                promoteOrInsert(L"ごろ着" + reading.substr(3), L"文脈");
                return;
            }
            // G27b. ごにん + で/です… is a head count (誤認ですが -> 五人ですが).
            if (startsWith(reading, L"ごにん") && startsWith(eff, L"誤認") &&
                restIn(reading.substr(3), {L"で", L"です", L"ですが", L"ぶん", L"ぶんの", L"まで", L"でいきます", L"でよやく"})) {
                promoteOrInsert(L"五人" + reading.substr(3), L"文脈");
                return;
            }
            // G29. Rare MS-IME picks in this corpus' everyday sentences.
            {
                static constexpr std::pair<std::wstring_view, std::wstring_view> kRare3[] = {
                    {L"昼根下", L"昼寝した"}, {L"昼ねし", L"昼寝し"}, {L"昼ね", L"昼寝"}, {L"洗濯ものを", L"洗濯物を"},
                    {L"従妹", L"いとこ"}, {L"従姉", L"いとこ"}, {L"従弟", L"いとこ"}, {L"従兄", L"いとこ"}};
                for (const auto& p : kRare3) {
                    if (startsWith(eff, p.first) && !(CuratedOn(32) && (startsWith(eff, L"従兄弟") || startsWith(eff, L"従姉妹")))) {
                        promoteOrInsert(std::wstring(p.second) + eff.substr(p.first.size()), L"文脈");
                        return;
                    }
                }
            }

            // ---- round 4 (v1.2.1): collocations a word-frequency model cannot see (the statistical engine picks the
            //      more frequent homophone: 雪が振って, 写真を取った, 葉を磨いた, 駅まで来るまで, 手前に経っています) ----
            auto oneOf = [](std::wstring_view set, wchar_t c) { return set.find(c) != std::wstring_view::npos; };
            // prevContext is the previous clause only. To let a collocation reach over one short adverb clause
            // (写真を|たくさん|撮った), prepend the clause before it, as the sentence hint rendered it.
            std::wstring widePrev = prevContext;
            if (!_clauseList.empty() && hintsLive && !prevContext.empty()) {
                for (size_t k = 0; k < _clauseList.size(); ++k) {
                    if (!ThisClause134(k, reading)) continue;
                    // v1.2.7 (homo127 bit 64): ... or over a quantity of any length (駐車場を|一台分|あけて), which the
                    // sentence conversion wrote with a numeral.
                    bool quantity = false;
                    if (k >= 2 && _clauseList[k - 1].size() > 4 && (Tune(L"homo127", 383) & 64)) {
                        if (const auto* h = HintAt134(k - 1)) {
                            quantity = !h->empty() && h->size() <= 8 &&
                                std::wstring_view(L"一二三四五六七八九十百千数何半0123456789").find((*h)[0]) != std::wstring_view::npos &&
                                    std::wstring_view(L"をがはもにでのとへ、").find(h->back()) == std::wstring_view::npos;
                        }
                    }
                    if (k >= 2 && (_clauseList[k - 1].size() <= 4 || quantity)) {
                        if (const auto* h = HintAt134(k - 2)) widePrev = *h + prevContext;
                    }
                    break;
                }
            }
            // Is `word` within `maxGap` characters of the end of the text converted so far?
            auto prevNear = [&](std::wstring_view word, size_t maxGap) {
                size_t pos = widePrev.rfind(word);
                return pos != std::wstring::npos && widePrev.size() - (pos + word.size()) <= maxGap;
            };
            // G30. Weather: 雪 / 雨 + が/は/も + ふる-forms is 降る.
            if ((prevLast == L'が' || prevLast == L'は' || prevLast == L'も') &&
                (endsWith(prevNoun, L"雪") || endsWith(prevNoun, L"雨") || endsWith(prevNoun, L"雹") || endsWith(prevNoun, L"あられ")) &&
                reading.size() >= 2 && reading[0] == L'ふ' && oneOf(L"るっりられ", reading[1]) && !startsWith(eff, L"降")) {
                promoteOrInsert(L"降" + reading.substr(1), L"文脈");
                return;
            }
            // G31. 写真 / 動画 + を (+ たくさん) + とる-forms is 撮る.
            //      (v1.2.8 wave 2, verb128b bit 128: not a compound verb that the model's dictionary has with 取 only:
            //       写真を|取り出したい, 取り込みたい. とり + an auxiliary / 直す etc. as CollocationTable::ConjOk reads
            //       a 連用形 is no compound: 撮りたい, 撮り直したい.)
            auto takeOnlyCompound = [&]() {
                if (!(Tune(L"verb128b", 0x7fffffff) & 128) || reading.size() < 4 || reading[1] != L'り' ||
                    CollocationTable::ConjOk(L'r', std::wstring_view(reading).substr(1), 1)) return false;
                for (size_t len = reading.size(); len >= 3; --len) {
                    uint32_t cnt = 0;
                    const AddyStatToken* toks = _mappedStat.Lookup(reading.substr(0, len), cnt);
                    for (uint32_t q = 0; toks && q < cnt; ++q) {
                        const std::wstring_view sv = _mappedStat.Surface(toks[q]);
                        if (!sv.empty() && sv[0] == L'撮') return false;
                    }
                }
                return true;
            };
            if ((prevNear(L"写真を", 5) || prevNear(L"動画を", 5) || prevNear(L"ビデオを", 5) || prevNear(L"写メを", 5)) &&
                reading.size() >= 2 && reading[0] == L'と' && oneOf(L"るっりられろ", reading[1]) && !startsWith(eff, L"撮") &&
                !takeOnlyCompound()) {
                // (verb128 bit 64: only the verb's Kanji is swapped when the clause's text is that verb in another
                //  Kanji, so the rest keeps its Kanji: 取りに行く -> 撮りに行く, not 撮りにいく.)
                if ((verb128 & 64) && eff.size() >= 2 && isKanji(eff[0]) && eff[1] == reading[1]) {
                    promoteOrInsert(L"撮" + eff.substr(1), L"文脈");
                    return;
                }
                promoteOrInsert(L"撮" + reading.substr(1), L"文脈");
                return;
            }
            // G32. Catching a cold: かぜを before ひく-forms is 風邪を (the verb keeps whatever spelling it had:
            //      風邪を引いた and 風邪をひいた are both in use, and v1.2.0's tests expect the former).
            if (reading == L"かぜを" && nextStarts({L"ひい", L"ひき", L"ひく", L"ひか", L"ひけ", L"こじらせ"}) && !startsWith(eff, L"風邪")) {
                promoteOrInsert(L"風邪を", L"文脈");
                return;
            }
            // G33. Brushing teeth: は + を before みが… is 歯を (葉を磨いた / 朝はを磨き / 今朝母を磨いた).
            if (nextStarts({L"みが"}) && endsWith(reading, L"はを") && eff.find(L'歯') == std::wstring::npos) {
                if (reading == L"はを") { promoteOrInsert(L"歯を", L"文脈"); return; }
                if (endsWith(reading, L"ははを") && endsWith(eff, L"母を")) {
                    promoteOrInsert(eff.substr(0, eff.size() - 2) + L"は歯を", L"文脈");
                    return;
                }
                if (endsWith(eff, L"はを") || endsWith(eff, L"葉を")) {
                    promoteOrInsert(eff.substr(0, eff.size() - 2) + L"歯を", L"文脈");
                    return;
                }
                static constexpr std::pair<std::wstring_view, std::wstring_view> kWhen[] = {
                    {L"よる", L"夜"}, {L"あさ", L"朝"}, {L"ひる", L"昼"}, {L"ばん", L"晩"}, {L"けさ", L"今朝"}, {L"こんや", L"今夜"},
                    {L"まいあさ", L"毎朝"}, {L"まいばん", L"毎晩"}};
                for (const auto& w : kWhen) {
                    if (reading.size() == w.first.size() + 2 && startsWith(reading, w.first)) {
                        promoteOrInsert(std::wstring(w.second) + L"歯を", L"文脈");
                        return;
                    }
                }
            }
            // G34. Standing somewhere: <place>に + たって(い)… is 立って, not 経って (手前に経っています).
            if (prevLast == L'に' && startsWith(eff, L"経") &&
                (reading == L"たって" || startsWith(reading, L"たってい") || startsWith(reading, L"たってる") || startsWith(reading, L"たってま"))) {
                promoteOrInsert(L"立" + reading.substr(1), L"文脈");
                return;
            }
            // G35. By car: "<place>まで くるまで…" / くるまで before going or a duration is 車で (駅まで来るまで行けますか).
            if (startsWith(reading, L"くるまで") && startsWith(eff, L"来るまで") && prevLast != L'が') {
                std::wstring rest = reading.substr(4);
                bool goes = rest.size() >= 2 && rest[0] == L'い' && oneOf(L"けきくっこ", rest[1]);
                // v1.2.3: also after から (ここから|くるまで|2時間かかる) and before a duration.
                if (goes || endsWith(prevContext, L"まで") || (rest.empty() && endsWith(prevContext, L"から")) ||
                    (rest.empty() && nextStarts({L"いけ", L"いき", L"いく", L"いっ", L"いこ", L"どのくらい", L"どれくらい", L"なんぷん",
                                                 L"かかり", L"かかる", L"でかけ", L"かよ", L"いちじかん", L"にじかん", L"さんじかん",
                                                 L"よじかん", L"ごじかん", L"すうじかん", L"なんじかん", L"はんにち", L"じゅっぷん",
                                                 L"じっぷん", L"じゅうごふん", L"にじゅっぷん", L"さんじゅっぷん", L"よんじゅっぷん",
                                                 L"ごふん", L"すうふん", L"やく"}))) {
                    if (goes) rest = L"行" + rest.substr(1);
                    promoteOrInsert(L"車で" + rest, L"文脈");
                    return;
                }
            }
            // G36. A family name before と申します, or after a department on the phone (営業部の山だと申します /
            //      経理部の砂糖です): the most frequent surname the model knows for that reading.
            if (_mappedStat.IsOpen() && reading.size() >= 3) {
                std::wstring name, tail;
                if (endsWith(reading, L"と") && nextStarts({L"もうし"})) {
                    name = reading.substr(0, reading.size() - 1); tail = L"と";
                } else if (endsWith(prevContext, L"部の") || endsWith(prevContext, L"課の")) {
                    static constexpr std::wstring_view kTails[] = {L"です", L"でございます", L"に", L"は", L"が", L"を"};
                    for (auto t : kTails) {
                        if (reading.size() > t.size() + 1 && endsWith(reading, t)) {
                            bool last = !hasNext;
                            bool phone = nextStarts({L"かわり", L"おつなぎ", L"つなぎ", L"かいぎちゅう", L"がいしゅつ", L"せきを", L"ふざい",
                                                     L"でんわ", L"やすみ", L"おやすみ", L"もどり"});
                            if ((t == L"です" || t == L"でございます") ? last : phone) {
                                name = reading.substr(0, reading.size() - t.size()); tail = std::wstring(t);
                            }
                            break;
                        }
                    }
                }
                if (name.size() >= 2) {
                    uint32_t cnt = 0;
                    const AddyStatToken* toks = _mappedStat.Lookup(name, cnt);
                    const AddyStatToken* bestTok = nullptr;
                    for (uint32_t k = 0; k < cnt; ++k) {
                        if (toks[k].lid == 1923 && toks[k].cost <= 5200 && (!bestTok || toks[k].cost < bestTok->cost)) bestTok = &toks[k];
                    }
                    if (bestTok) {
                        std::wstring want(_mappedStat.Surface(*bestTok));
                        if (!want.empty() && !startsWith(eff, want)) {
                            promoteOrInsert(want + tail, L"文脈");
                            return;
                        }
                    }
                }
            }
            // G37. 上野 the place before まで/に/で/へ/から/の (上のまでは地下鉄で -> 上野までは).
            if (startsWith(reading, L"うえの") && startsWith(eff, L"上の") && prevLast != L'の' &&
                restIn(reading.substr(3), {L"まで", L"までは", L"までの", L"に", L"には", L"で", L"では", L"へ", L"から", L"の",
                                           L"えき", L"えきで", L"えきに", L"えきまで"})) {
                promoteOrInsert(L"上野" + reading.substr(3), L"文脈");
                return;
            }
            // G38. Running into someone: <person>に偶然 + あう-forms is 会う (母に偶然あった).
            if ((endsWith(widePrev, L"に偶然") || endsWith(widePrev, L"にばったり")) && reading.size() >= 2 && reading[0] == L'あ' &&
                oneOf(L"っいうえわお", reading[1]) && (isHira(eff) || eff[0] == L'合' || eff[0] == L'有')) {
                promoteOrInsert(L"会" + reading.substr(1), L"文脈");
                return;
            }
            // G39. A device / load + (が/は) + おもい… is 重い, not 思い (スマホ思いみたい).
            if (startsWith(eff, L"思") && prevLast != L'の' && prevLast != 0 &&
                (prevNounEnd || ((prevLast == L'が' || prevLast == L'は' || prevLast == L'も') && !prevIsPerson())) &&
                (restIn(reading, {L"おもい", L"おもいな", L"おもいね", L"おもいよ", L"おもいみたい", L"おもいです", L"おもいんだけど",
                                  L"おもいけど", L"おもくて", L"おもかった", L"おもすぎ", L"おもすぎる", L"おもくなった"}))) {
                promoteOrInsert(L"重" + reading.substr(2), L"文脈");
                return;
            }
            // G40. もとに + もどす is 元に戻す (データを下に戻した).
            if (reading == L"もとに" && nextStarts({L"もど"}) && eff != L"元に") {
                promoteOrInsert(L"元に", L"文脈");
                return;
            }
            // G42 (v1.2.3). ねた at the end of a sentence after an adverb / a て-form / a particle is 寝た, not the noun ネタ
            //      (赤ちゃんがやっとネタ, 雨音を聞きながらネタ). ネタ stays after の / な / a noun-modifying form (寿司のネタ).
            if (startsWith(reading, L"ねた") && startsWith(eff, L"ネタ") && !hasNext && prevLast != 0 &&
                oneOf(L"とらにくてでもがっ", prevLast) &&
                restIn(reading.substr(2), {L"", L"よ", L"ね", L"よね", L"の", L"わ", L"かな", L"けど", L"から", L"ので", L"みたい", L"らしい"})) {
                promoteOrInsert(L"寝た" + reading.substr(2), L"文脈");
                return;
            }
            // ---- round 5 (v1.2.4): 2,400 new everyday sentences. Function-word look-alikes the word-frequency
            //      model gets wrong whatever the nouns are (お茶化水, 連休中二, 手元において, 本屋によって). ----
            if (_mappedStat.IsOpen() && Tune(L"g124", 1) != 0) {
                // The readings of the whole sentence (for "does the sentence talk about …" tests).
                std::wstring sentence;
                if (hintsLive) for (const auto& c : _clauseList) sentence += c;
                auto sentenceHas = [&](std::initializer_list<std::wstring_view> ws) {
                    for (auto w : ws) if (sentence.find(w) != std::wstring::npos) return true;
                    return false;
                };
                // The text before this clause ends with <place> + に / にも / には (the particle clause may stand alone:
                // リビング|に|おいたら). `strict` = only words that are places by themselves (本屋, 郵便局, 実家).
                auto placeBeforeNi = [&](std::wstring_view s, bool needNi) {
                    if (needNi) {
                        if (s.size() >= 2 && (s.back() == L'は' || s.back() == L'も') && s[s.size() - 2] == L'に') s.remove_suffix(2);
                        else if (!s.empty() && s.back() == L'に') s.remove_suffix(1);
                        else return false;
                    }
                    static constexpr std::wstring_view kPlace[] = {
                        L"屋", L"店", L"局", L"館", L"院", L"駅", L"湯", L"朝市", L"実家", L"家", L"宅", L"会社", L"学校", L"園",
                        L"寺", L"神社", L"役所", L"銀行", L"スーパー", L"コンビニ", L"カフェ", L"モール", L"デパート", L"ストア",
                        L"ショップ", L"センター", L"ポスト", L"温泉", L"空港", L"ホテル", L"港", L"宿", L"目的地", L"現地",
                        L"会場", L"頂上", L"山頂", L"売り場", L"市場", L"薬局", L"交番", L"図書館", L"パーキング", L"エリア"};
                    for (auto p : kPlace) if (s.size() >= p.size() && s.substr(s.size() - p.size()) == p) return true;
                    return false;
                };
                // G43. A lone か between two nouns is the particle (お茶か水, 企画かマーケティング), not the suffix 化.
                if (reading == L"か" && eff == L"化" && hasNext && prevNounEnd &&
                    !nextStarts({L"し", L"す", L"さ", L"でき", L"を", L"が", L"に", L"の", L"も", L"は", L"へ", L"と", L"で", L"、"})) {
                    promoteOrInsert(L"か", L"文脈");
                    return;
                }
                // G44. <period>ちゅうに is 中に (連休中に, 十一月中に, お休み中に), not 中二 = the school year.
                //      (中二 is a trending word, so the sentence hint alone does not replace it.)
                if (endsWith(reading, L"ちゅうに") && (endsWith(eff, L"中二") || endsWith(top.text, L"中二")) &&
                    (reading.size() > 4 || (prevLast != 0 && !oneOf(L"はがのもとでに、", prevLast)))) {
                    const std::wstring& b = endsWith(eff, L"中二") ? eff : top.text;
                    promoteOrInsert(b.substr(0, b.size() - 1) + L"に", L"文脈");
                    return;
                }
                // G45. <thing>が + あわない / あいません is 合う (在庫が会わない, 金額が会いません).
                bool thingGa = prevLast == L'が' && !prevIsPerson();
                if (!thingGa && hintsLive && restIn(prevContext, {L"どうしても", L"なかなか", L"全然", L"ぜんぜん", L"まったく", L"全く",
                                                                 L"うまく", L"少し", L"ちょっと", L"微妙に"})) {
                    // 答えが|どうしても|あわない: the が phrase stands one adverb before
                    for (size_t k = 2; k < _clauseList.size(); ++k) {
                        if (!ThisClause134(k, reading)) continue;
                        const std::wstring& r2 = _clauseList[k - 2];
                        thingGa = !r2.empty() && r2.back() == L'が';
                        break;
                    }
                }
                if (thingGa && startsWith(eff, L"会") &&
                    (startsWith(reading, L"あわな") || startsWith(reading, L"あいませ"))) {
                    promoteOrInsert(L"合" + eff.substr(1), L"文脈");
                    return;
                }
                // G46. 置く left in Hiragana.
                //  (a) を + おく-forms (湿気取りをおいたら). Not 送る / 遅れる / 起こす / 犯す, not after a て-form.
                if (prevLast == L'を' && isHira(eff) && reading.size() >= 2 && reading[0] == L'お') {
                    const wchar_t c1 = reading[1], c2 = reading.size() >= 3 ? reading[2] : 0;
                    bool oku = false;
                    if (c1 == L'い') oku = c2 != 0 && oneOf(L"たてとち", c2);
                    else if (c1 == L'く') oku = c2 == 0 || !oneOf(L"るれらりっろ", c2);
                    else if (c1 == L'き') oku = c2 == 0 || oneOf(L"まに、", c2) || startsWith(reading, L"おきたい") || startsWith(reading, L"おきなが");
                    else if (c1 == L'か') oku = c2 != 0 && oneOf(L"なれず", c2);
                    else if (c1 == L'け') oku = c2 == 0 || oneOf(L"るばなま", c2);
                    if (oku) {
                        promoteOrInsert(L"置" + reading.substr(1), L"文脈");
                        return;
                    }
                }
                //  (b) に + おいた / おいて + auxiliary (リビングにおいたら, 手元においている, 一番上において|あるので):
                //      the compound particle において is never followed by た or by ある / いる / おく / ください.
                {
                    auto auxAfterTe = [&](std::wstring_view x) {
                        static constexpr std::wstring_view kAux[] = {
                            L"ある", L"あり", L"あっ", L"いる", L"いた", L"いて", L"いま", L"いな", L"おく", L"おき", L"おい", L"おこ",
                            L"くださ", L"ほし", L"もい", L"もよ", L"もら", L"いただ", L"から", L"くる", L"きた", L"きま", L"みる",
                            L"みた", L"みて", L"みま", L"しま", L"あげ", L"くれ"};
                        for (auto a : kAux) if (x.size() >= a.size() && x.substr(0, a.size()) == a) return true;
                        return false;
                    };
                    auto okuTail = [&](std::wstring_view tail) { // what follows おい
                        if (tail.empty()) return false;
                        if (oneOf(L"たとち", tail[0])) return true;
                        if (tail[0] != L'て') return false;
                        tail.remove_prefix(1);
                        if (tail.empty()) return hasNext && auxAfterTe(nextClause);
                        return auxAfterTe(tail) || (tail == L"る" || tail == L"た" || startsWith(std::wstring(tail), L"ます") ||
                                                    startsWith(std::wstring(tail), L"ね") || startsWith(std::wstring(tail), L"よ"));
                    };
                    const size_t rp = reading.rfind(L"におい");
                    const size_t ep = eff.rfind(L"におい");
                    if (rp != std::wstring::npos && rp > 0 && ep != std::wstring::npos && ep > 0 &&
                        reading.size() - rp == eff.size() - ep && okuTail(std::wstring_view(reading).substr(rp + 3))) {
                        promoteOrInsert(eff.substr(0, ep) + L"に置い" + eff.substr(ep + 3), L"文脈");
                        return;
                    }
                    if (startsWith(reading, L"おい") && isHira(eff) && (endsWith(widePrev, L"に") || endsWith(widePrev, L"にも")) &&
                        widePrev.size() >= 2 && !endsWith(widePrev, L"ように") && !endsWith(widePrev, L"ために") &&
                        okuTail(std::wstring_view(reading).substr(2))) {
                        promoteOrInsert(L"置" + reading.substr(1), L"文脈");
                        return;
                    }
                }
                // G47. <place>に + よって / よった / よろう is 寄る (本屋によって、雑誌を買った; 銭湯によったら), unless the
                //      sentence says that something differs / depends (店によって値段が違う).
                if (!sentenceHas({L"ちが", L"ことな", L"さまざま", L"それぞれ", L"まちまち", L"ばらばら", L"かわる", L"かわり", L"かわっ",
                                  L"きまる", L"きまり", L"きまっ", L"さゆう", L"いろいろ"})) {
                    auto afterYotte = [&]() {
                        return !hasNext || nextStarts({L"、", L"かえ", L"いく", L"いこ", L"いっ", L"いき", L"みよ", L"みる", L"みた", L"みま",
                                                       L"から", L"きた", L"くる", L"かっ", L"かい"});
                    };
                    static constexpr std::wstring_view kTails[] = {L"によって", L"によったら", L"によってから", L"によってみ"};
                    for (auto t : kTails) {
                        const size_t rp = reading.rfind(t);
                        if (rp == std::wstring::npos || reading.size() - rp > t.size() + 4) continue;
                        const size_t ep = eff.rfind(L"によっ");
                        if (ep == std::wstring::npos || reading.size() - rp != eff.size() - ep) continue;
                        const bool place = rp == 0 ? placeBeforeNi(prevContext, false)
                                                   : placeBeforeNi(std::wstring_view(eff).substr(0, ep), false);
                        if (place && (t != L"によって" || reading.size() - rp > t.size() || afterYotte())) {
                            promoteOrInsert(eff.substr(0, ep) + L"に寄っ" + eff.substr(ep + 3), L"文脈");
                            return;
                        }
                        break;
                    }
                    if (isHira(eff) && placeBeforeNi(widePrev, true) &&
                        (startsWith(reading, L"よった") || startsWith(reading, L"よって") || startsWith(reading, L"よろう") ||
                         startsWith(reading, L"よりたい") || startsWith(reading, L"よります") || reading == L"よる" ||
                         reading == L"よるよ" || reading == L"よるね" ||
                         (reading == L"よっ" && nextStarts({L"たら", L"た", L"て"})))) {
                        promoteOrInsert(L"寄" + reading.substr(1), L"文脈");
                        return;
                    }
                }
                // G48. Arrival left in Hiragana: <place>について + いる-forms (目的地について|いました), 早くついた,
                //      、ついた|とたんに.
                {
                    const size_t rp = reading.rfind(L"について");
                    const size_t ep = eff.rfind(L"について");
                    if (rp != std::wstring::npos && rp + 4 == reading.size() && ep != std::wstring::npos && ep + 4 == eff.size() &&
                        hasNext && nextStarts({L"いま", L"いた", L"いる", L"いて", L"いな", L"から", L"しま"}) &&
                        (rp == 0 ? placeBeforeNi(prevContext, false) : placeBeforeNi(std::wstring_view(eff).substr(0, ep), false))) {
                        promoteOrInsert(eff.substr(0, ep) + L"に着いて", L"文脈");
                        return;
                    }
                    if (isHira(eff) && (startsWith(reading, L"ついた") || startsWith(reading, L"つきま") || startsWith(reading, L"つきそう")) &&
                        (endsWith(prevContext, L"早く") || endsWith(prevContext, L"遅く") || endsWith(prevContext, L"無事に") ||
                         endsWith(prevContext, L"やっと") || endsWith(prevContext, L"ようやく") ||
                         (prevLast == L'、' && reading == L"ついた" && nextStarts({L"とたん", L"とき", L"ころ", L"ばかり"})))) {
                        promoteOrInsert(L"着" + reading.substr(1), L"文脈");
                        return;
                    }
                }
                // G49. Meeting someone, with the particle in a clause of its own or after …ぶりに
                //      (田中さん|に|あったよ, 十年ぶりに|あったが).
                if (isHira(eff) && reading.size() >= 3 && reading[0] == L'あ' && reading[1] == L'っ' && oneOf(L"たて", reading[2])) {
                    bool person = endsWith(widePrev, L"ぶりに");
                    if (!person && widePrev.size() >= 3 && (widePrev.back() == L'に' || widePrev.back() == L'と')) {
                        static constexpr std::wstring_view kWho[] = {
                            L"さん", L"ちゃん", L"くん", L"君", L"先生", L"友人", L"友達", L"同級生", L"上司", L"先輩", L"後輩",
                            L"彼", L"彼女", L"恋人", L"家族", L"両親", L"社長", L"部長", L"課長", L"担当者", L"お客様"};
                        const std::wstring_view who = std::wstring_view(widePrev).substr(0, widePrev.size() - 1);
                        for (auto w : kWho) if (who.size() >= w.size() && who.substr(who.size() - w.size()) == w) { person = true; break; }
                    }
                    if (person) {
                        promoteOrInsert(L"会" + reading.substr(1), L"文脈");
                        return;
                    }
                }
                // G50. <clock time> + おき at the end is 起き (七時起き); 十五分おきに stays.
                if (reading == L"おき" && isHira(eff) && (endsWith(prevContext, L"時") || endsWith(prevContext, L"時半")) &&
                    (!hasNext || nextStarts({L"だ", L"で", L"、", L"な"}))) {
                    promoteOrInsert(L"起き", L"文脈");
                    return;
                }
                // G51. つきに before an amount is 月に (月に一万円).
                if (reading == L"つきに" && isHira(eff) && hasNext &&
                    nextStarts({L"いち", L"にか", L"にせ", L"にま", L"さん", L"よん", L"ご", L"ろく", L"なな", L"はち", L"きゅう", L"じゅう",
                                L"ひゃく", L"せん", L"すう", L"なん", L"いっ"})) {
                    promoteOrInsert(L"月に", L"文脈");
                    return;
                }
                // G52. その / この / あの + けん, and <verb>けん at the end of a note, is 件 (その県、承知しました).
                if (startsWith(reading, L"けん") && (startsWith(eff, L"県") || startsWith(eff, L"券") || startsWith(eff, L"件"))) {
                    const std::wstring rest = reading.substr(2);
                    const bool demo = prevContext == L"その" || prevContext == L"この" || prevContext == L"あの" ||
                                      prevContext == L"例の" || prevContext == L"先日の" || prevContext == L"先ほどの";
                    const bool restOk = restIn(rest, {L"", L"は", L"を", L"で", L"に", L"も", L"です", L"ですが", L"ですけど", L"について",
                                                     L"につきまして", L"に関して", L"だけど", L"なんだけど", L"なのですが"});
                    const bool afterVerb = rest.empty() && (!hasNext || nextClause == L"、") && prevLast != 0 &&
                                           oneOf(L"るたい", prevLast) && prevContext.size() >= 3;
                    // 不具合の|けんですが (G10 knows only the short tails)
                    const bool afterNo = prevLast == L'の' && prevNoun.size() >= 2 && !startsWith(eff, L"券") &&
                                         restIn(rest, {L"ですが", L"ですけど", L"ですけれど", L"でして", L"だけど", L"なのですが", L"に関して"});
                    // (この券は使えません: a ticket keeps 券 when the sentence talks about using / buying it)
                    const bool ticket = startsWith(eff, L"券") &&
                        sentenceHas({L"つか", L"りよう", L"ゆうこう", L"わりびき", L"かっ", L"かい", L"こうかん", L"ちけっと", L"くーぽん"});
                    // (An already right 件 is confirmed here, before a short collocation row can replace it:
                    //  この件は|わたし… met the row 券 + 渡す.)
                    if (((demo && restOk) || afterVerb || afterNo) && !ticket) {
                        promoteOrInsert(L"件" + rest, L"文脈");
                        return;
                    }
                }
                // G53. News: a sentence- / clause-initial しは whose sentence tells what the city decided is 市は (死は, 詩は).
                if (reading == L"しは" && (prevContext.empty() || prevLast == L'、') && hasNext &&
                    (eff == L"死は" || eff == L"詩は" || eff == L"氏は" || eff == L"しは") &&
                    sentenceHas({L"ほうしん", L"けんとう", L"けいかく", L"はっぴょう", L"よさん", L"じょうれい", L"ほじょ", L"むしょう",
                                 L"たいぐう", L"ぞうはつ", L"せいび", L"どうにゅう", L"じっし", L"みなおし", L"ぼしゅう", L"よびかけ",
                                 L"たいさく", L"こうひょう", L"せっち", L"じょせい", L"ちょうみん", L"しみん", L"じゅうみん", L"きめた"})) {
                    promoteOrInsert(L"市は", L"文脈");
                    return;
                }
                // G55. こんき / らいき is the business term 今期 / 来期 unless the sentence is about a sports season.
                if ((startsWith(eff, L"今季") || startsWith(eff, L"来季")) && (startsWith(reading, L"こんき") || startsWith(reading, L"らいき")) &&
                    !sentenceHas({L"しーずん", L"ゆうしょう", L"りーぐ", L"せんしゅ", L"しあい", L"かいまく", L"ちーむ", L"かんとく", L"だりつ",
                                  L"とくてん", L"ごーる", L"れんしょう", L"ほーむらん", L"とうしゅ", L"いせき", L"ふゆ", L"なつ",
                                  L"りゅうこう", L"いんふる", L"かふん", L"きゃんぷ", L"すきー", L"ゆき"})) {
                    promoteOrInsert(eff.substr(0, 1) + L"期" + eff.substr(2), L"文脈");
                    return;
                }
                // G56. みて + もらう / いただく in a sentence about an illness is 診て (早めに診てもらいたい).
                {
                    const size_t ep = eff.rfind(L"見て");
                    const size_t rp = reading.rfind(L"みて");
                    if (ep != std::wstring::npos && rp != std::wstring::npos && eff.size() - ep == reading.size() - rp) {
                        const std::wstring after = reading.substr(rp + 2);
                        bool ask = startsWith(after, L"もら") || startsWith(after, L"いただ") ||
                                   (after.empty() && nextStarts({L"もら", L"いただ"}));
                        // v1.2.5: 様子を見ていただけますか (a nursery teacher watching a child) is not a doctor's examination.
                        if ((rp >= 4 && reading.compare(rp - 4, 4, L"ようすを") == 0) || (rp == 0 && endsWith(prevContext, L"様子を")))
                            ask = false;
                        // (いしゃ but not かいしゃ / がいしゃ; ないか = 内科 would also be 誤字がないか)
                        bool doctor = false;
                        for (size_t q = sentence.find(L"いしゃ"); q != std::wstring::npos && !doctor; q = sentence.find(L"いしゃ", q + 1)) {
                            doctor = q == 0 || (sentence[q - 1] != L'か' && sentence[q - 1] != L'が');
                        }
                        if (ask && (doctor ||
                                    sentenceHas({L"びょういん", L"くりにっく", L"しんさつ", L"じゅしん", L"しょほう", L"くすりを", L"せきが",
                                                 L"ねつが", L"いたむ", L"いたみ", L"いたくて", L"はれて", L"けがを", L"しょうじょう",
                                                 L"つめもの", L"むしば", L"おくば", L"はぐき", L"ひふか", L"じびか", L"せいけいげか",
                                                 L"ほっしん", L"めまい", L"はきけ", L"ずつう", L"ふくつう", L"ほねに", L"ほねが", L"だぼく",
                                                 L"こっせつ", L"れんとげん", L"しんだん"}))) {
                            promoteOrInsert(eff.substr(0, ep) + L"診" + eff.substr(ep + 1), L"文脈");
                            return;
                        }
                    }
                }
                // G57. いきは … かえりは: the outward trip is 行き (息は飛行機).
                if (startsWith(eff, L"息") && restIn(reading, {L"いきは", L"いきも", L"いきの", L"いきに", L"いきだけ"}) &&
                    sentenceHas({L"かえり"})) {
                    promoteOrInsert(L"行き" + reading.substr(2), L"文脈");
                    return;
                }
                // G58. <time>まで + あいている is 開いている (夜七時まで空いている).
                if (endsWith(prevContext, L"まで") && startsWith(eff, L"空い") && startsWith(reading, L"あいて")) {
                    promoteOrInsert(L"開" + eff.substr(1), L"文脈");
                    return;
                }
                // G59. <noun>の + あと + から / は / に is 後 (メンテナンスの後から). たあと stays in Hiragana.
                if (prevLast == L'の' && isHira(eff) && restIn(reading, {L"あとから", L"あとは", L"あとに", L"あとも", L"あとには", L"あとの"})) {
                    _polishRule = AddyTrust::Weak; promoteOrInsert(L"後" + reading.substr(2), L"文脈");
                    return;
                }
                // G60. Sentence- / clause-initial いま before more clauses is 今 (今バスに乗ったところ).
                if (reading == L"いま" && isHira(eff) && hasNext && (prevContext.empty() || prevLast == L'、')) {
                    promoteOrInsert(L"今", L"文脈");
                    return;
                }
                // G61. <verb>なか、 is 中、 (高齢化が進む中、).
                if (endsWith(reading, L"なか") && endsWith(eff, L"なか") && eff.size() >= 4 && hasNext && nextClause == L"、" &&
                    oneOf(L"るくすつむぶぐうた", eff[eff.size() - 3]) && isKanji(eff[0])) {
                    promoteOrInsert(eff.substr(0, eff.size() - 2) + L"中", L"文脈");
                    return;
                }
                // G62. <topic>は + なんですか is 何ですか.
                if (prevLast == L'は' && isHira(eff) && restIn(reading, {L"なんですか", L"なんでしょうか", L"なんでしょう"})) {
                    promoteOrInsert(L"何" + reading.substr(2), L"文脈");
                    return;
                }
                // ---- round 6 (v1.2.4): what was still wrong after the v1.2.4 collocation rows. Each rule names the
                //      words that tell the two readings apart; without them the clause is left as it is. ----
                auto endsAny = [](std::wstring_view s, std::initializer_list<std::wstring_view> ws) {
                    for (auto w : ws) if (s.size() >= w.size() && s.substr(s.size() - w.size()) == w) return true;
                    return false;
                };
                // G63. ご紹介に + あずかり… is written in Hiragana (ご紹介にあずかりました田中です).
                if (startsWith(reading, L"あずか") && startsWith(eff, L"預") &&
                    (endsWith(prevContext, L"紹介に") || endsWith(prevContext, L"招きに") || endsWith(prevContext, L"招待に"))) {
                    promoteOrInsert(reading, L"文脈");
                    return;
                }
                // G64. <span of time / range>に + わたって is the Hiragana function word (約半日にわたって); 海を渡って stays.
                if (prevLast == L'に' && startsWith(eff, L"渡") &&
                    (startsWith(reading, L"わたって") || startsWith(reading, L"わたった") || reading == L"わたり" || reading == L"わたる")) {
                    const std::wstring_view span = std::wstring_view(prevContext).substr(0, prevContext.size() - 1);
                    if (endsAny(span, {L"日", L"日間", L"時間", L"年", L"年間", L"か月", L"ヶ月", L"カ月", L"週間", L"回", L"度", L"多岐",
                                       L"長期", L"範囲", L"全域", L"世代", L"生涯", L"項目", L"ページ", L"キロ", L"メートル", L"細部",
                                       L"全般", L"方面", L"分野", L"長時間", L"数日", L"将来", L"公私", L"詳細"})) {
                        promoteOrInsert(reading, L"文脈");
                        return;
                    }
                }
                // G65. <person>に + すすめられ…, and すすめてくれた without an object, is 勧める (人に勧められた食堂).
                if (startsWith(reading, L"すすめ") && startsWith(eff, L"進め")) {
                    const std::wstring rest = reading.substr(3);
                    bool recommend = false;
                    if (startsWith(rest, L"られ") && prevLast == L'に') {
                        const std::wstring_view who = std::wstring_view(prevContext).substr(0, prevContext.size() - 1);
                        recommend = endsAny(who, {L"人", L"さん", L"先生", L"友人", L"友達", L"店員", L"医者", L"医師", L"知人", L"親",
                                                  L"母", L"父", L"先輩", L"上司", L"同僚", L"彼", L"彼女", L"家族", L"妻", L"夫", L"姉", L"兄"});
                    }
                    if (startsWith(rest, L"てくれ") && prevLast != 0 && !oneOf(L"をがはもにで", prevLast)) recommend = true;
                    if (recommend) {
                        promoteOrInsert(L"勧" + eff.substr(1), L"文脈");
                        return;
                    }
                }
                // G66. <organisation>に (+ how long) + つとめ… is 勤める (銀行に五年間勤めておりました).
                if (startsWith(reading, L"つとめ") && (startsWith(eff, L"努め") || startsWith(eff, L"務め"))) {
                    bool work = false;
                    if (prevLast == L'に') {
                        work = endsAny(std::wstring_view(prevContext).substr(0, prevContext.size() - 1),
                                       {L"会社", L"銀行", L"役所", L"病院", L"工場", L"商社", L"メーカー", L"企業", L"事務所", L"支店",
                                        L"本社", L"店", L"局", L"署", L"庁", L"省", L"学校", L"大学", L"園"});
                    } else if (endsAny(prevContext, {L"年", L"年間", L"長年", L"か月", L"ヶ月", L"まで"})) {
                        work = sentenceHas({L"かいしゃに", L"ぎんこうに", L"やくしょに", L"びょういんに", L"こうじょうに", L"めーかーに",
                                            L"きぎょうに", L"じむしょに", L"しょうしゃに", L"だいがくに", L"がっこうに"});
                    }
                    if (work) {
                        promoteOrInsert(L"勤" + eff.substr(1), L"文脈");
                        return;
                    }
                }
                // G67. かえなく / かえずに / かえた without an object, in a sentence about shopping, is 買える (弁当ならすぐ買えた).
                if (startsWith(reading, L"かえ") && prevLast != 0 && !oneOf(L"をにへと", prevLast) &&
                    (startsWith(eff, L"変え") || startsWith(eff, L"替え") || startsWith(eff, L"代え") || startsWith(eff, L"換え"))) {
                    const std::wstring rest = reading.substr(2);
                    if ((startsWith(rest, L"なく") || startsWith(rest, L"ず") || rest == L"た" || startsWith(rest, L"たの") ||
                         startsWith(rest, L"たけ") || startsWith(rest, L"なかっ") || startsWith(rest, L"ない") ||
                         startsWith(rest, L"ませ") || startsWith(rest, L"まし") || startsWith(rest, L"ます")) &&
                        sentenceHas({L"よさん", L"ねあが", L"ねだん", L"ぷれぜんと", L"べんとう", L"みせは", L"みせで", L"おみせ",
                                     L"ぎょうれつ", L"うりき", L"かいもの", L"おかね", L"ざいこ", L"ちけっと", L"げんてい",
                                     L"こんびに", L"すーぱー", L"つうはん"}) &&
                        !sentenceHas({L"せってい", L"よてい", L"かみがた", L"ぱすわーど", L"ほうしん", L"けいかく", L"でざいん", L"ひょうじょう"})) {
                        promoteOrInsert(L"買" + eff.substr(1), L"文脈");
                        return;
                    }
                }
                // G68. <thing>の + きき + が / は before a word of degree is 効き (エアコンの効きが悪い).
                if (restIn(reading, {L"ききが", L"ききは", L"ききも"}) && prevLast == L'の' && !startsWith(eff, L"効") && hasNext &&
                    nextStarts({L"わる", L"いい", L"よい", L"よく", L"よか", L"すご", L"あま", L"つよ", L"よわ", L"いまいち", L"ばつぐん"})) {
                    promoteOrInsert(L"効き" + reading.substr(2), L"文脈");
                    return;
                }
                // G69. <something to borrow> + かして is 貸して (ノート貸して, 教科書貸してくれる？), not the suffix 化.
                {
                    auto lendable = [&](std::wstring_view s) {
                        return endsAny(s, {L"ノート", L"教科書", L"傘", L"ペン", L"辞書", L"消しゴム", L"充電器", L"お金", L"鍵", L"自転車",
                                           L"タオル", L"電卓", L"はさみ", L"定規", L"シャーペン", L"鉛筆", L"参考書", L"体操服", L"上着",
                                           L"ハンカチ", L"ティッシュ"});
                    };
                    if (reading == L"か" && eff == L"化" && hasNext && nextStarts({L"して", L"した", L"します", L"しまし"}) && lendable(prevContext)) {
                        promoteOrInsert(L"貸", L"文脈");
                        return;
                    }
                    const size_t kp = eff.find(L"化し");
                    if (kp != std::wstring::npos && kp > 0 && reading.find(L"かし") != std::wstring::npos &&
                        lendable(std::wstring_view(eff).substr(0, kp))) {
                        promoteOrInsert(eff.substr(0, kp) + L"貸し" + eff.substr(kp + 2), L"文脈");
                        return;
                    }
                }
                // G70. きゅうこう as the predicate (休講です, 休講になった) is the cancelled class unless the sentence is about trains.
                if (startsWith(reading, L"きゅうこう") && startsWith(eff, L"急行")) {
                    const std::wstring rest = reading.substr(5);
                    const bool pred = restIn(rest, {L"です", L"だ", L"だって", L"らしい", L"だった", L"でした", L"だよ", L"かな", L"になった",
                                                   L"になる", L"になりました", L"になります", L"のおしらせ", L"のれんらく"}) ||
                                      (rest == L"に" && nextStarts({L"なっ", L"なる", L"なり"}));
                    if (pred && !sentenceHas({L"でんしゃ", L"えき", L"のりかえ", L"とま", L"かくえき", L"とっきゅう", L"かいそく", L"ほーむ",
                                              L"れっしゃ", L"つうか", L"のって", L"のった", L"のる", L"うんてん", L"ばす"})) {
                        // v1.2.8 (topic128 bit 2): unless the topic of the sentence asks for another spelling (学校が|休校に|なった)
                        std::wstring w = L"休講" + eff.substr(2), t;
                        if (topicDecide(w, t)) w = t;
                        promoteOrInsert(w, L"文脈");
                        return;
                    }
                }
                // G71. 文系 + かりけいか is か理系か.
                if (startsWith(reading, L"かりけいか") && !startsWith(eff, L"か理系") && endsWith(prevContext, L"文系")) {
                    promoteOrInsert(L"か理系か" + reading.substr(5), L"文脈");
                    return;
                }
                // G73. ひ + は / が in a sentence about a fire being put out is 火 (火は約二時間後に消し止められた).
                if (restIn(reading, {L"ひ", L"ひは", L"ひが", L"ひを", L"ひも"}) && startsWith(eff, L"日") && prevLast != L'の' &&
                    sentenceHas({L"けしとめ", L"もえうつ", L"もえひろが", L"えんしょう", L"ぜんしょう", L"しょうぼう", L"ちんか", L"ほのお"})) {
                    promoteOrInsert(L"火" + eff.substr(1), L"文脈");
                    return;
                }
                // G74. うつる in a sentence about a camera / a photo is 写る (逆光で顔が暗く写ってしまった).
                if (reading.size() >= 3 && startsWith(reading, L"うつ") && oneOf(L"っるらりれ", reading[2]) && startsWith(eff, L"映") &&
                    sentenceHas({L"かめら", L"しゃしん", L"ぎゃっこう", L"れんず", L"ぴんと", L"ふらっしゅ", L"さつえい"}) &&
                    !sentenceHas({L"ぼうはん", L"てれび", L"がめん", L"もにたー", L"えいぞう", L"どうが", L"かがみ", L"すいめん", L"びでお"})) {
                    promoteOrInsert(L"写" + eff.substr(1), L"文脈");
                    return;
                }
                // G76. らいん on a factory floor is ライン, not the app (第二工場のラインで異常が見つかり).
                if (startsWith(reading, L"らいん") && startsWith(eff, L"LINE") &&
                    (sentenceHas({L"こうじょう", L"せいさん", L"せいぞう", L"きかい", L"かどう", L"だいいちらいん", L"だいにらいん",
                                  L"だいさんらいん", L"ごうかくらいん", L"ぼーだーらいん"}) ||
                     (reading == L"らいんが" && nextStarts({L"とま", L"うご", L"かどう"})))) {
                    promoteOrInsert(L"ライン" + eff.substr(4), L"文脈");
                    return;
                }
                // v1.2.10 (curated1210 bit 4) G76b. ライン / スイッチ joined to a noun (合格ライン, 製造ライン, 電源スイッチ, 工場のライン) is
                // the common word; LINE and Switch follow people and the time (個人LINE, 昨日LINE) or the maker (任天堂Switch).
                if (CuratedOn(4) && prevLast != 0 && ((startsWith(reading, L"らいん") && (startsWith(eff, L"LINE") || startsWith(top.text, L"LINE"))) ||
                                                      (startsWith(reading, L"すいっち") && (startsWith(eff, L"Switch") || startsWith(top.text, L"Switch"))))) {
                    const bool line = reading[0] == L'ら';
                    const bool joined = (prevLast >= 0x4E00 && prevLast <= 0x9FFF) || (prevLast >= 0x30A1 && prevLast <= 0x30FA) || prevLast == L'ー' || prevLast == L'々';
                    const bool maker = line ? endsAny(prevContext, {L"公式", L"個人", L"家族", L"会社", L"仕事", L"業務", L"グループ", L"友達", L"友人", L"学校", L"サークル", L"部活",
                                                                    L"店", L"店舗", L"夫婦", L"親子", L"同期", L"社内", L"クラス", L"ママ友", L"両親", L"姉妹", L"兄弟", L"彼女", L"彼氏",
                                                                    L"彼", L"父", L"母", L"妻", L"夫", L"旦那", L"息子", L"娘", L"上司", L"先輩", L"後輩", L"昨日", L"今日", L"明日", L"今朝",
                                                                    L"昨夜", L"昨晩", L"今夜", L"今", L"毎日", L"毎朝", L"毎晩", L"後", L"後日", L"最近", L"時々", L"既読", L"深夜", L"直接", L"電話",
                                                                    L"メール", L"全員", L"一回", L"一度", L"何回", L"何度", L"先生", L"本人", L"担当者", L"お客様", L"バイト", L"チーム"})
                                            : endsAny(prevContext, {L"任天堂", L"ニンテンドー", L"新型", L"旧型", L"初代", L"中古", L"本体", L"次世代", L"昨日", L"今日", L"最近", L"毎日", L"限定", L"版"});
                    const bool thing = endsAny(prevContext, {L"工場の", L"製品の", L"目の", L"眉の", L"体の", L"顎の", L"首の", L"足の", L"脚の", L"壁の", L"照明の", L"電気の", L"電源の",
                                                             L"部屋の", L"エアコンの", L"電灯の", L"機械の", L"非常用の", L"手元の"});
                    if ((joined && !maker) || thing) {
                        promoteOrInsert((line ? L"ライン" : L"スイッチ") + reading.substr(line ? 3 : 4), L"文脈");
                        return;
                    }
                }
                // G77. …と|<person>が|いっている: the clause two back ends with the quoting と, so the verb is 言う (妻が言っている).
                if (startsWith(eff, L"行っ") && prevLast != 0 && oneOf(L"がはも", prevLast) && hintsLive &&
                    (startsWith(reading, L"いってい") || startsWith(reading, L"いってる") || startsWith(reading, L"いってた") ||
                     startsWith(reading, L"いってお") || startsWith(reading, L"いってま"))) {
                    for (size_t k = 2; k < _clauseList.size(); ++k) {
                        if (!ThisClause134(k, reading)) continue;
                        const std::wstring& q = _clauseList[k - 2];
                        const bool quote = (q.size() >= 3 && endsWith(q, L"って")) ||
                                           (q.size() >= 3 && q.back() == L'と' && oneOf(L"いただるうくすつぬむぶぐよねかな", q[q.size() - 2]) &&
                                            !endsAny(q, {L"こと", L"ひと", L"あと", L"もっと", L"きっと", L"ずっと", L"やっと", L"ちょっと"}));
                        if (quote) {
                            promoteOrInsert(L"言" + eff.substr(1), L"文脈");
                            return;
                        }
                        break;
                    }
                }
                // G78. Function-word いう: a definition (…とは、…ことをいう) and …からといって are written in Hiragana.
                if (startsWith(eff, L"言") &&
                    ((endsWith(prevContext, L"ことを") && restIn(reading, {L"いう", L"いいます"}) && sentenceHas({L"とは"})) ||
                     ((endsWith(prevContext, L"からと") || endsWith(prevContext, L"かと")) && startsWith(reading, L"いって")))) {
                    promoteOrInsert(reading, L"文脈");
                    return;
                }
                // G79. あってる as "is it right?" after で, and 私には + あっている, is 合う (この道で合ってる？).
                if (startsWith(reading, L"あって") && startsWith(eff, L"会っ")) {
                    const std::wstring rest = reading.substr(3);
                    const bool rightQ = prevLast == L'で' && restIn(rest, {L"る", L"ますか", L"ますよね", L"いますか", L"るよね", L"るかな", L"るか", L"ます"});
                    const bool suits = endsAny(prevContext, {L"私には", L"わたしには", L"自分には", L"僕には", L"体には", L"肌には", L"性に", L"体質に"}) &&
                                       (startsWith(rest, L"い") || startsWith(rest, L"る") || startsWith(rest, L"な"));
                    if (rightQ || suits) {
                        promoteOrInsert(L"合" + eff.substr(1), L"文脈");
                        return;
                    }
                }
                // G80. 今度 + あった + とき, and やっと + あえて, is 会う (今度会ったときに詳しく話すね).
                if (isHira(eff) && reading == L"あった" && nextStarts({L"とき"}) &&
                    (prevContext == L"今度" || prevContext == L"この前" || prevContext == L"次に" || prevContext == L"前に" ||
                     prevContext == L"最後に" || prevContext == L"先日" || prevContext == L"初めて" || prevContext == L"久しぶりに")) {
                    promoteOrInsert(L"会った", L"文脈");
                    return;
                }
                if (isHira(eff) && startsWith(reading, L"あえて") && endsAny(prevContext, {L"やっと", L"ようやく", L"久しぶりに", L"ついに"})) {
                    promoteOrInsert(L"会" + reading.substr(1), L"文脈");
                    return;
                }
                // G81. まる + 一日 / 一晩 / 一週間 is 丸 (丸一日使って).
                if (reading == L"まる" && !startsWith(eff, L"丸") && hasNext &&
                    (nextClause == L"いち" || nextStarts({L"いちにち", L"ひとばん", L"ふつか", L"みっか", L"いっしゅうかん", L"いっかげつ", L"いちねん"}))) {
                    promoteOrInsert(L"丸", L"文脈");
                    return;
                }
                // G82. <verb>て + みよう… is the Hiragana auxiliary (受けてみようかと考えている).
                if (prevLast == L'て' && prevContext.size() >= 3 && isKanji(prevContext[0]) && startsWith(reading, L"みよう") && startsWith(eff, L"見よう")) {
                    promoteOrInsert(reading, L"文脈");
                    return;
                }
            }
            // ---- round 6 (v1.2.5): 2,400 more sentences in 16 new fields (shopping, child care, cooking, money, care,
            //      paperwork, transport, housing, games, music, love, science, history, farming, business). ----
            if (_mappedStat.IsOpen() && Tune(L"g125", 1) != 0) {
                std::wstring sentence;
                size_t myIdx = (size_t)-1;
                if (hintsLive) {
                    for (size_t k = 0; k < _clauseList.size(); ++k) {
                        sentence += _clauseList[k];
                        if (myIdx == (size_t)-1 && ThisClause134(k, reading)) myIdx = k;
                    }
                }
                auto sentenceHas = [&](std::initializer_list<std::wstring_view> ws) {
                    for (auto w : ws) if (sentence.find(w) != std::wstring::npos) return true;
                    return false;
                };
                auto endsAny = [](std::wstring_view s, std::initializer_list<std::wstring_view> ws) {
                    for (auto w : ws) if (s.size() >= w.size() && s.substr(s.size() - w.size()) == w) return true;
                    return false;
                };
                // Reading of the clause `back` places before this one (empty when unknown).
                auto clauseBefore = [&](size_t back) -> std::wstring {
                    if (myIdx == (size_t)-1 || myIdx < back) return std::wstring();
                    return _clauseList[myIdx - back];
                };
                // G83. 言う written as 行く: <what is said>を + いって / いった / いっても (何を言っても, 失礼なことを言って,
                //      愚痴ばかり言って), 誰にも + いって, 何と + いっても. Not after a route (道を行く, 坂を行った).
                if (startsWith(eff, L"行") && reading.size() >= 3 && reading[0] == L'い' && reading[1] == L'っ' &&
                    (reading[2] == L'て' || reading[2] == L'た' || reading[2] == L'ち')) {
                    const bool said =
                        (prevLast == L'を' && !endsAny(prevContext, {L"道を", L"路を", L"通りを", L"坂を", L"川を", L"海を", L"空を", L"先を",
                                                                    L"前を", L"後ろを", L"横を", L"方を", L"中を", L"線を", L"コースを", L"ルートを"})) ||
                        endsAny(prevContext, {L"ことばかり", L"愚痴ばかり", L"文句ばかり", L"悪口ばかり", L"わがままばかり", L"ぐちばかり",
                                              L"誰にも", L"だれにも", L"何と", L"なんと", L"何て", L"なんて"});
                    if (said) {
                        _polishRule = AddyTrust::Weak; promoteOrInsert(L"言" + eff.substr(1), L"文脈");
                        return;
                    }
                }
                // G84. はじめて at the head of the sentence, after a comma, or after やっと / 生まれて / 今日 … is 初めて
                //      (やっと初めて行ける, 初めて行く場所). 始めて follows an object (練習を始めて), a verb stem (通い|始めて)
                //      or から / もう一度 (小さなことから始めて), so only these left contexts are taken.
                if (startsWith(reading, L"はじめて") && startsWith(eff, L"始めて") &&
                    (prevContext.empty() || prevLast == L'、' ||
                     endsAny(prevContext, {L"やっと", L"ようやく", L"ついに", L"生まれて", L"人生で", L"今日", L"昨日", L"先日", L"今回",
                                           L"今年", L"去年", L"最近", L"先週", L"先月", L"実は", L"私は", L"私も", L"僕は", L"僕も"}))) {
                    const std::wstring b2 = clauseBefore(2);
                    // v1.2.10: 始めてから, 始めている, 始めてください: a verb form, no 初めて
                    const std::wstring_view rest = std::wstring_view(eff).substr(3);
                    bool verbForm = false;
                    if (CuratedOn(8)) {
                        for (std::wstring_view s : { L"から", L"いる", L"いた", L"いて", L"いない", L"います", L"いまし", L"いませ", L"いれば", L"ください",
                                                     L"しまう", L"しまっ", L"しまい", L"おく", L"おき", L"もらう", L"もらっ", L"もらい" })
                            verbForm |= rest.substr(0, s.size()) == s;
                        verbForm |= !rest.empty() && (rest[0] == L'る' || (rest[0] == L'た' && (rest.size() == 1 || std::wstring_view(L"んのかよねらと").find(rest[1]) != std::wstring_view::npos)));
                        verbForm |= rest.empty() && nextStarts({L"います", L"いまし", L"いませ", L"いる", L"いた", L"いない", L"ください", L"しまう", L"しまっ", L"おきま", L"おいて", L"もらう", L"もらっ", L"もらい"});
                    }
                    if (!verbForm && (b2.empty() || b2.back() != L'を')) {
                        promoteOrInsert(L"初めて" + eff.substr(3), L"文脈");
                        return;
                    }
                }
                // G85. 会う after 初めて / 直接 / 実際に (初めて会った日, 直接会って話した), and あえて + うれしい (会えてうれしかった).
                if (reading.size() >= 3 && reading[0] == L'あ' && (isHira(eff) || startsWith(eff, L"合") || startsWith(eff, L"有")) &&
                    ((endsAny(prevContext, {L"初めて", L"直接", L"実際に", L"久々に"}) &&
                      (startsWith(reading, L"あった") || startsWith(reading, L"あって") || startsWith(reading, L"あえ") ||
                       startsWith(reading, L"あいたい") || startsWith(reading, L"あいま"))) ||
                     (startsWith(reading, L"あえて") && (reading.size() > 3 ? (reading.find(L"うれし", 3) == 3 || reading.find(L"よかった", 3) == 3)
                                                                         : nextStarts({L"うれし", L"よかった", L"たのし", L"ほんとうに"}))))) {
                    promoteOrInsert(L"会" + reading.substr(1), L"文脈");
                    return;
                }
                // G86. おし + の / が / に / を… is the fan word 推し (推しの笑顔, 押しが主演する舞台). 押しが強い / 押しに弱い stay.
                if (startsWith(eff, L"押し") && startsWith(reading, L"おし") && prevLast != L'を' &&
                    restIn(reading.substr(2), {L"の", L"が", L"に", L"を", L"は", L"も", L"と", L"から", L"の子", L"かつ"}) &&
                    !nextStarts({L"つよ", L"よわ", L"つえ", L"つよく"})) {
                    promoteOrInsert(L"推し" + eff.substr(2), L"文脈");
                    return;
                }
                // G87. ねんのため is 念のため (年のため).
                if (startsWith(reading, L"ねんのため") && startsWith(eff, L"年の")) {
                    promoteOrInsert(L"念" + eff.substr(1), L"文脈");
                    return;
                }
                // G88. Time passing after a length of time is the Hiragana たつ (三日たっても, 一年しかたっていない, 一時間もたっていた).
                if (reading.size() >= 2 && reading[0] == L'た' && oneOf(L"っちつたて", reading[1]) &&
                    (startsWith(eff, L"立") || startsWith(eff, L"経") || startsWith(eff, L"建") || startsWith(eff, L"発"))) {
                    std::wstring_view p(prevContext);
                    for (std::wstring_view part : {L"しか", L"ほど", L"くらい", L"ぐらい", L"近く", L"以上", L"も", L"が", L"は"}) {
                        if (p.size() > part.size() && p.substr(p.size() - part.size()) == part) { p.remove_suffix(part.size()); break; }
                    }
                    if (endsAny(p, {L"日", L"年", L"か月", L"ヶ月", L"カ月", L"か月間", L"分", L"秒", L"時間", L"週間", L"年間", L"日間", L"週"})) {
                        promoteOrInsert(reading, L"文脈");
                        return;
                    }
                }
                // G89. おおやさん is the landlord 大家さん (大谷さん).
                if (startsWith(reading, L"おおやさん") && startsWith(eff, L"大谷")) {
                    promoteOrInsert(L"大家" + eff.substr(2), L"文脈");
                    return;
                }
                // G90. しゃない in a sentence about trains / buses is 車内 (社内).
                if (startsWith(reading, L"しゃない") && startsWith(eff, L"社内") &&
                    sentenceHas({L"でんしゃ", L"ばす", L"えき", L"しんかんせん", L"れっしゃ", L"たくしー", L"ひこうき", L"つうきん", L"のりこ",
                                 L"じょうしゃ", L"うんてん", L"しゃりょう", L"まんいん", L"つりかわ"})) {
                    promoteOrInsert(L"車内" + eff.substr(2), L"文脈");
                    return;
                }
                // G91. ゆうべ (+ は / の) is written in Hiragana (ゆうべは長電話に…). MS-IME / the model split it as 夕|べ.
                // (v1.2.10: nor 昨夜, which is typed さくや.)
                if (startsWith(reading, L"ゆうべ") &&
                    ((startsWith(eff, L"夕") && eff.find(L"べ") == std::wstring::npos) || (CuratedOn(512) && startsWith(eff, L"昨夜"))) &&
                    restIn(reading.substr(3), {L"", L"は", L"の", L"も", L"から", L"、"})) {
                    promoteOrInsert(reading, L"文脈");
                    return;
                }
                // G92. 吐く written as 履く in a sentence about being sick (子どもが何度も吐いている, 犬が突然吐く).
                if (startsWith(eff, L"履") && reading.size() >= 2 && reading[0] == L'は' &&
                    !sentenceHas({L"くつ", L"ずぼん", L"すかーと", L"すりっぱ", L"さんだる", L"ぶーつ", L"げた", L"はきもの", L"ぱんつ",
                                  L"たいつ", L"すにーかー", L"ながぐつ", L"じーんず", L"はかま", L"きゃたぴら", L"たび"}) &&
                    sentenceHas({L"なんども", L"なんかい", L"げり", L"ねつ", L"きもちわる", L"たいちょう", L"びょういん", L"じゅうい",
                                 L"ぐあい", L"はきけ", L"しょうにか", L"とつぜん", L"よって", L"よい", L"ちを", L"もどし"})) {
                    promoteOrInsert(L"吐" + eff.substr(1), L"文脈");
                    return;
                }
                // G94. <family member>が + なくなっ… is 亡くなる (親がなくなったあとの相続).
                if (startsWith(reading, L"なくな") && (isHira(eff) || startsWith(eff, L"無く")) &&
                    endsAny(prevContext, {L"親が", L"父が", L"母が", L"祖父が", L"祖母が", L"夫が", L"妻が", L"主人が", L"父親が", L"母親が",
                                          L"おじいちゃんが", L"おばあちゃんが", L"祖父母が", L"両親が", L"義父が", L"義母が", L"恩師が"})) {
                    promoteOrInsert(L"亡" + reading.substr(1), L"文脈");
                    return;
                }
                // G95. 皮 / 殻 + を / が + むく… is the Hiragana むく (皮をむいて, 殻がきれいにむけない), not 向く.
                if (startsWith(eff, L"向") && reading.size() >= 2 && reading[0] == L'む' && oneOf(L"くいけかこ", reading[1]) &&
                    (endsAny(prevContext, {L"皮を", L"皮が", L"殻を", L"殻が", L"かわを", L"からを", L"薄皮を", L"外皮を"}) ||
                     (endsAny(prevContext, {L"きれいに", L"うまく", L"簡単に", L"するっと", L"つるっと"}) &&
                      (clauseBefore(2).find(L"から") != std::wstring::npos || clauseBefore(2).find(L"かわ") != std::wstring::npos)))) {
                    promoteOrInsert(reading, L"文脈");
                    return;
                }
                // G93. こうえん in a sentence about a stage / concert is 公演 (公園).
                if (startsWith(reading, L"こうえん") && startsWith(eff, L"公園") &&
                    sentenceHas({L"らいぶ", L"ぶたい", L"ちけっと", L"こんさーと", L"つあー", L"げきだん", L"かしゅ", L"ばんど", L"みゅーじかる",
                                 L"しゅえん", L"かいえん", L"しゅつえん", L"らいにち", L"おーけすとら", L"かぶき", L"えんそう"})) {
                    promoteOrInsert(L"公演" + eff.substr(2), L"文脈");
                    return;
                }
            }
            // G54 (v1.2.4). Permission / concession: て / で / でも / ても + よい is written in Hiragana (切り替えてよいそうなので).
            if (_mappedStat.IsOpen() && Tune(L"g124", 1) != 0 && startsWith(reading, L"よい") && startsWith(eff, L"良い") &&
                prevLast != 0 && oneOf(L"てでも", prevLast)) {
                promoteOrInsert(L"よい" + eff.substr(2), L"文脈");
                return;
            }
            // G96 (v1.2.6). Evaluation after が / と / の / ほうが / も: よい is written in Hiragana (塗り直すのがよい,
            // メモしていくとよい, バランスのよい食事). Tuning sentences: よい 30 : 良い 13 overall.
            if (_mappedStat.IsOpen() && Tune(L"g126", 1) != 0 && startsWith(reading, L"よい") && startsWith(eff, L"良い") &&
                prevLast != 0 && oneOf(L"がとのも", prevLast) &&
                [&] { for (const wchar_t* w : {L"都合の", L"仲の", L"運の", L"調子の", L"具合の", L"気前の", L"頭の", L"威勢の", L"景気の"}) { const std::wstring s(w); if (prevContext.size() >= s.size() && prevContext.compare(prevContext.size() - s.size(), s.size(), s) == 0) return false; } return true; }()) {
                promoteOrInsert(L"よい" + eff.substr(2), L"文脈");
                return;
            }
            // G97 (v1.2.6). <past verb>た / だ + かいが(あ / な) is 甲斐, written かい (続けたかいがあった), never 海 / 会 / 貝.
            if (_mappedStat.IsOpen() && Tune(L"g126", 1) != 0 && (reading == L"かいが" || startsWith(reading, L"かいがあ") || startsWith(reading, L"かいがな")) && !startsWith(eff, L"かい") &&
                (prevLast == L'た' || prevLast == L'だ')) {
                promoteOrInsert(reading, L"文脈");
                return;
            }
            // G41. Collocation table (Collocation.h): the word next to this clause decides between homophones
            //      (経費を生産 -> 精算, 講座を開く -> 口座を, 体温を図ります -> 測ります). The second-word form is applied
            //      only when the rest of the clause is plain okurigana, i.e. the current rendering ends the same way.
            //      Part of the v1.2.1 engine: without the model file the behaviour stays that of v1.2.0.
            // v1.2.8 (seg128 bit 8): a clause the sentence conversion left as a Hiragana function phrase (ほうが, ことが,
            // ように) is not the first word of a row: 変えた|ほうが|みやすい must not become 邦画 + 観やすい.
            const bool funcPhrase = (Tune(L"seg128", 255) & 8) && isHira(eff) && eff == reading && IsNaturalHiraganaWord(eff);
            if (statTuning.useCollocations && _mappedStat.IsOpen() &&
                eff.find_first_of(L"0123456789０１２３４５６７８９") == std::wstring::npos) { // 6時 stays 6時 (not 六時)
                const CollocationTable& ct = CollocationTable::Get();
                std::wstring want;
                const int homo127 = Tune(L"homo127", 8191 & ~128);
                // homo127 bit 32: the reading of the clauses before this one, so that a row is taken only when its first
                // word is read as the row says (敵を|うつ: 敵 = てき here, the row 敵 = かたき + 討つ does not hold).
                std::wstring prevReading;
                if ((homo127 & 32) && hintsLive) {
                    for (size_t k = 0; k < _clauseList.size(); ++k) {
                        if (ThisClause134(k, reading)) break;
                        prevReading += _clauseList[k];
                    }
                }
                const std::wstring* prevReadingP = (homo127 & 32) && !prevReading.empty() ? &prevReading : nullptr;
                // v1.2.3: the table says how much of the reading follows the row's word (`restLen`), so a current
                // rendering that spells the stem otherwise is re-based on it: 抑えてあります -> 押さえてあります,
                // 取り直したい -> 撮り直したい (the rest of the rendering, 直したい, is kept).
                auto rebase = [&](std::wstring& w, size_t restLen) {
                    if (restLen == 0 || restLen >= reading.size() || restLen >= w.size()) return false;
                    const size_t stemLen = reading.size() - restLen;
                    auto kanjiCh = [](wchar_t c) { return (c >= 0x4E00 && c <= 0x9FFF) || c == 0x3005; };
                    auto hiraCh = [](wchar_t c) { return c >= 0x3041 && c <= 0x3096; };
                    size_t head = 0; // the leading Kanji of the current rendering = its spelling of the stem
                    while (head < eff.size() && kanjiCh(eff[head])) ++head;
                    if (head == 0 || head >= eff.size() || head > stemLen) return false;
                    size_t run = head; // the Hiragana that follows it
                    while (run < eff.size() && hiraCh(eff[run])) ++run;
                    if (run == head) return false;
                    const std::wstring kana = eff.substr(head, run - head);
                    size_t p = std::wstring::npos; // where that Hiragana stands in the reading
                    if (run == eff.size()) {
                        if (kana.size() < reading.size() && reading.compare(reading.size() - kana.size(), kana.size(), kana) == 0)
                            p = reading.size() - kana.size();
                    } else {
                        p = reading.find(kana, head);
                    }
                    if (p == std::wstring::npos || p < head || p > stemLen || stemLen - p > kana.size()) return false;
                    // 話|を is the noun, not the verb stem 話し + を: the row's okurigana is missing and a particle follows.
                    if (p == stemLen && hiraCh(w[w.size() - restLen - 1]) &&
                        std::wstring_view(L"をがはもにでのとへや").find(reading[stemLen]) != std::wstring_view::npos) return false;
                    w = w.substr(0, w.size() - restLen) + eff.substr(head + (stemLen - p));
                    return true;
                };
                // v1.2.3: `want` is the same word form as the current rendering (its Hiragana tail is the common tail),
                // or the current rendering is still unconverted.
                auto sameForm = [&](const std::wstring& w) {
                    size_t common = 0;
                    while (common < w.size() && common < eff.size() && w[w.size() - 1 - common] == eff[eff.size() - 1 - common]) ++common;
                    size_t kanaTail = 0;
                    for (size_t k = w.size(); k-- > 0;) {
                        if (!((w[k] >= 0x3041 && w[k] <= 0x3096) || w[k] == L'ー')) break;
                        ++kanaTail;
                    }
                    return common >= kanaTail || isHira(eff);
                };
                size_t lemRest = 0;
                // v1.2.3 (measured, off by default: tune key collocAgree): an adjacent row that names the rendering
                // this clause already has would confirm it and stop the sentence-scope forms below ('*' rows, topic
                // forms). On the development sentences this fixed nothing and broke one (去年より|慎重が一センチ縮んで:
                // a short prefix row "confirmed" 慎重 before the '*' row 身長 + 縮む could correct it).
                bool adjacentAgrees = false;
                // (homo127 bit 1024: when the wider context fails, the previous clause alone: 毎日|卵を|うんで, where 毎日卵
                //  reads as one Kanji word and hides the one-Kanji word 卵.)
                size_t brLen = 0;
                const bool secondHit = !prevContext.empty() &&
                    (ct.DecideSecond(widePrev, reading, want, &lemRest, false, prevReadingP, &brLen) ||
                     ((homo127 & 1024) && widePrev != prevContext && ct.DecideSecond(prevContext, reading, want, &lemRest, false, prevReadingP, &brLen)));
                const bool secondAgrees = secondHit && want == eff; // (v1.2.8, homo128 bit 4096 below)
                if (secondHit && want == eff) {
                    adjacentAgrees = Tune(L"collocAgree", 0) != 0;
                } else if (secondHit) {
                    size_t common = 0; // length of the common Hiragana tail of `want` and the current rendering
                    while (common < want.size() && common < eff.size() &&
                           want[want.size() - 1 - common] == eff[eff.size() - 1 - common]) ++common;
                    size_t kanaTail = 0;
                    for (size_t k = want.size(); k-- > 0;) {
                        if (!((want[k] >= 0x3041 && want[k] <= 0x3096) || want[k] == L'ー')) break;
                        ++kanaTail;
                    }
                    // A line that keeps the word in Hiragana (汗を|かいた, うまく|いった): `want` is all Hiragana, so the
                    // test above cannot hold; the current rendering must then be Kanji + the same okurigana (書いた, 行った).
                    size_t effKana = 0;
                    for (size_t k = eff.size(); k-- > 0;) {
                        if (!(eff[k] >= 0x3041 && eff[k] <= 0x3096)) break;
                        ++effKana;
                    }
                    const bool keepsKana = isHira(want) && common > 0 && common >= effKana;
                    bool formOk = common >= kanaTail || isHira(eff) || keepsKana;
                    // v1.2.8 (homo128 bit 1024): a rendering that is only the reading in Katakana (こむ -> コム) is as
                    // unconverted as Hiragana, so a lemma row may replace it too (週末は|混む).
                    if (!formOk && (homo128 & 1024) && eff.size() == reading.size() && !isHira(want)) {
                        bool kata = true;
                        for (size_t k = 0; kata && k < eff.size(); ++k)
                            kata = eff[k] == reading[k] || (reading[k] >= 0x3041 && reading[k] <= 0x3096 && eff[k] == reading[k] + 0x60);
                        // v1.2.8 (topic128 bit 1): not a loanword (チェックカード, カメラ): the Katakana has no loanword
                        // marker (ー, small kana, ヴ) and the dictionary also spells its reading with Kanji (こむ: 混む 込む).
                        if (kata && (topic128 & 1)) {
                            size_t run = 0;
                            while (run < eff.size() && eff[run] >= 0x30A1 && eff[run] <= 0x30FC) ++run;
                            bool native = run > 0 && !HasLoanwordMarker(eff.substr(0, run));
                            if (native) {
                                native = false;
                                std::vector<MappedCandEntry> v;
                                if (_mappedJp.IsOpen() && GetDictionary().Japanese().Lookup(reading.substr(0, run), v, 24))
                                    for (const auto& e : v) if (HasKanjiChar(e.text)) { native = true; break; }
                            }
                            kata = native;
                        }
                        formOk = kata;
                    }
                    if (!formOk && lemRest > 0) formOk = rebase(want, lemRest) && want != eff;
                    // v1.2.8 (homo128 bit 512): the current rendering is a bare Kanji noun (滝, 回) where the lemma row
                    // reads the clause as the verb's 連用形 and the next clause goes on with the second half of a
                    // compound verb or an auxiliary (ご飯|たき|わすれた -> 炊き, 五羽|かい|はじめました -> 飼い).
                    if (!formOk && lemRest > 0 && lemRest <= 2 && (homo128 & 512) && hasNext && allKanji(eff) &&
                        want.size() > lemRest && want.compare(want.size() - lemRest, lemRest, reading, reading.size() - lemRest, lemRest) == 0 &&
                        isKanji(want[want.size() - lemRest - 1])) {
                        for (const wchar_t* c : {L"わす", L"はじ", L"おわ", L"おえ", L"つづ", L"すぎ", L"なお", L"だし", L"だす", L"だせ",
                                                 L"ます", L"まし", L"ませ", L"たい", L"たく", L"たか", L"なが", L"そう", L"やす", L"にく"})
                            if (startsWith(nextClause, c)) { formOk = true; break; }
                    }
                    // v1.2.7 (homo127 bit 4096): the current rendering has no Hiragana at all (大森, 包, 書い→ none) and the
                    // row's reading covers the whole word: what is left of the clause is nothing or one particle
                    // (牛丼の|おおもり -> 大盛り, ギフト用の|つつみ -> 包み). A short row that ends inside a word (書類 -> 書るい)
                    // leaves more than a particle and stays blocked.
                    if (!formOk && lemRest == 0 && brLen > 0 && (homo127 & 4096)) {
                        const std::wstring restR = reading.substr(brLen);
                        bool noHira = eff.size() > restR.size() && eff.compare(eff.size() - restR.size(), restR.size(), restR) == 0;
                        for (size_t k = 0; noHira && k + restR.size() < eff.size(); ++k) if (eff[k] >= 0x3041 && eff[k] <= 0x3096) noHira = false;
                        bool particleRest = restR.empty();
                        for (const wchar_t* p : {L"を", L"が", L"に", L"で", L"は", L"も", L"の", L"と", L"へ", L"や", L"から", L"まで", L"より"})
                            if (restR == p) particleRest = true;
                        // (not when the row only adds okurigana to the same Kanji: 話を -> 話しを is the noun, not 話す)
                        const std::wstring effHead = eff.substr(0, eff.size() - restR.size());
                        const bool sameKanji = want.compare(0, effHead.size(), effHead) == 0;
                        if (noHira && particleRest && !isHira(want) && !sameKanji) formOk = true;
                    }
                    // v1.2.7 (homo127 bit 2048): a prefix row names only the head word (瓶 -> 便) and the rest of the clause
                    // is the reading in Kana: keep the rest of the current rendering (便に振り替えて, not 便にふりかえて).
                    if (!formOk && lemRest == 0 && (homo127 & 2048)) {
                        size_t h = 0, h2 = 0;
                        while (h < want.size() && isKanji(want[h])) ++h;
                        while (h2 < eff.size() && isKanji(eff[h2])) ++h2;
                        if (h > 0 && h == h2 && h < want.size() && h < eff.size() && want[h] == eff[h] && !isKanji(eff[h])) {
                            want = want.substr(0, h) + eff.substr(h);
                            formOk = want != eff;
                        }
                    }
                    if (!formOk && lemRest == 0 && gCollocationOptions.lemma) {
                        // The prefix row does not fit this word form (会場は|抑えてあります, row おさえ / 押さえ): a
                        // lemma row, whose conjugation the table has checked, may be re-based on the rendering.
                        std::wstring w2;
                        if (ct.DecideSecond(widePrev, reading, w2, &lemRest, true, prevReadingP) && w2 != eff &&
                            (sameForm(w2) || (rebase(w2, lemRest) && w2 != eff))) {
                            want = w2;
                            formOk = true;
                        }
                    }
                    if (formOk) {
                        _polishRule = AddyTrust::Second; promoteOrInsert(want, L"文脈");
                        return;
                    }
                }
                // v1.2.7 (homo127 bit 256): the clause is a verb stem cut off from its auxiliary (すすめ|られて, おさえ|られない,
                // ね|られて): the row's conjugation check needs the auxiliary, so the next clause is read with it.
                if (!secondHit && (homo127 & 256) && hasNext && !prevContext.empty() && isHira(nextClause) &&
                    (startsWith(nextClause, L"られ") || startsWith(nextClause, L"させ") || startsWith(nextClause, L"れる") ||
                     startsWith(nextClause, L"れた") || startsWith(nextClause, L"れて") || startsWith(nextClause, L"れな"))) {
                    std::wstring w;
                    size_t lr = 0;
                    if (ct.DecideSecond(widePrev, reading + nextClause, w, &lr, false, prevReadingP) &&
                        w.size() > nextClause.size() && w.compare(w.size() - nextClause.size(), nextClause.size(), nextClause) == 0) {
                        w.resize(w.size() - nextClause.size());
                        size_t common = 0;
                        while (common < w.size() && common < eff.size() && w[w.size() - 1 - common] == eff[eff.size() - 1 - common]) ++common;
                        size_t kanaTail = 0;
                        for (size_t k = w.size(); k-- > 0;) { if (!((w[k] >= 0x3041 && w[k] <= 0x3096) || w[k] == L'ー')) break; ++kanaTail; }
                        if (w != eff && !isHira(w) && common >= kanaTail && common < w.size()) {
                            promoteOrInsert(w, L"文脈");
                            return;
                        }
                    }
                }
                // v1.2.8 G4 (howto128 bit 2): the clause is the 連用形 of a verb cut off from かた (天ぷらの|あげ|かた,
                // 布団の|ほし|かた): the lemma row's conjugation check needs かた (an ichidan stem alone is no form), so the
                // next clause is read with it. A rendering that is a bare Kanji noun (星) gives way to the verb (干し).
                if ((howto128 & 2) && !(secondHit && want == eff) && hasNext && !prevContext.empty() &&
                    CollocationTable::HowtoClause(nextClause)) {
                    std::wstring w;
                    size_t lr = 0;
                    if (ct.DecideSecond(widePrev, reading + nextClause, w, &lr, true, prevReadingP) &&
                        lr >= nextClause.size() && w.size() > nextClause.size() &&
                        w.compare(w.size() - nextClause.size(), nextClause.size(), nextClause) == 0) {
                        w.resize(w.size() - nextClause.size());
                        size_t common = 0;
                        while (common < w.size() && common < eff.size() && w[w.size() - 1 - common] == eff[eff.size() - 1 - common]) ++common;
                        size_t kanaTail = 0;
                        for (size_t k = w.size(); k-- > 0;) { if (!((w[k] >= 0x3041 && w[k] <= 0x3096) || w[k] == L'ー')) break; ++kanaTail; }
                        bool ok = w != eff && !isHira(w) && common >= kanaTail && common < w.size();
                        if (!ok && w != eff && !isHira(w) && allKanji(eff) && kanaTail > 0 && kanaTail < w.size() &&
                            reading.size() > kanaTail && w.compare(w.size() - kanaTail, kanaTail, reading, reading.size() - kanaTail, kanaTail) == 0)
                            ok = true;
                        if (ok) {
                            promoteOrInsert(w, L"文脈");
                            return;
                        }
                    }
                }
                // v1.2.8 G4 (howto128 bit 4): the next clause is such a 連用形 cut off from かた (缶の|あけ|かた): for the
                // first word, LemmaStarts reads it with the かた clause after it.
                std::wstring nextHowto;
                if ((howto128 & 4) && hasNext && hintsLive) {
                    for (size_t k = 0; k + 2 < _clauseList.size(); ++k) {
                        if (!ThisClause134(k, reading)) continue;
                        if (_clauseList[k + 1] == nextClause && CollocationTable::HowtoClause(_clauseList[k + 2]))
                            nextHowto = nextClause + _clauseList[k + 2];
                        break;
                    }
                }
                bool lightPartner = false;
                // v1.2.7 (homo127 bit 2): the light-partner guard below holds only when the table also names another
                // spelling of this word with that partner (自信が|ある and 地震が|ある). A row that alone names the word
                // with ある / ない is evidence like any other (異常は|なくて, ご清聴|ありがとう).
                bool otherSpelling = true;
                const bool firstHit = hasNext && !funcPhrase && (ct.DecideFirst(reading, nextClause, want, &lightPartner,
                                                                 (homo127 & 2) ? &otherSpelling : nullptr) ||
                    // v1.2.8 (homo128 bit 256): after ご / お that the rendering also has in Kana (ご不法に|せっし -> ご訃報に)
                    (!eff.empty() && eff[0] == reading[0] &&
                     ct.DecideFirstHonor(reading, nextClause, want, &lightPartner, (homo127 & 2) ? &otherSpelling : nullptr)) ||
                    (!nextHowto.empty() && ct.DecideFirst(reading, nextHowto, want, &lightPartner, (homo127 & 2) ? &otherSpelling : nullptr)));
                if (firstHit && want == eff) {
                    adjacentAgrees = Tune(L"collocAgree", 0) != 0;
                } else if (firstHit && secondAgrees && (homo128 & 4096)) {
                    // v1.2.8 (homo128 bit 4096): the row with the previous word already names the current rendering
                    // (番組の|構成が|終わった): the row with the next word (校正 + 終わる) does not overrule it, and the
                    // forms below treat the clause as confirmed.
                    want = eff;
                } else if (firstHit) {
                    bool effHasKanji = false;
                    for (wchar_t c : eff) if (c >= 0x4E00 && c <= 0x9FFF) { effHasKanji = true; break; }
                    // (ある itself keeps the guard: 一時間|いじょう|あるので is 以上 although only 異常 + ある is in the table)
                    const bool aru = nextClause.size() >= 2 && nextClause[0] == L'あ' && oneOf(L"るりっれろ", nextClause[1]) &&
                                     !startsWith(nextClause, L"ありがと");
                    if (!(lightPartner && (otherSpelling || aru) && effHasKanji && statTuning.collocationLightGuard)) {
                        _polishRule = AddyTrust::First; promoteOrInsert(want, L"文脈");
                        return;
                    }
                }
                // v1.2.7 (homo127 bit 1): both words of a row inside ONE clause (じしんにそなえて, きをつかわなくて,
                // あとをたたない). The forms above only look across clause boundaries, and the whole-sentence conversion
                // often keeps "A + particle + B" in one clause. The reading is cut after a particle, the rendering at the
                // same place (exactly one place must fit), and each half is decided like an adjacent clause.
                if (!firstHit && !secondHit && (homo127 & 1) && reading.size() >= 4 && !isHira(eff)) {
                    auto hiraC = [](wchar_t c) { return c >= 0x3041 && c <= 0x3096; };
                    auto kanjiC = [](wchar_t c) { return (c >= 0x4E00 && c <= 0x9FFF) || c == 0x3005 || (c >= 0x30A1 && c <= 0x30FC); };
                    // Could rendering `e` be the conversion of reading `r`? Its Hiragana, in order, are in `r`; a
                    // leading / trailing Hiragana run is the start / end of `r`.
                    auto fits = [&](std::wstring_view e, std::wstring_view r) {
                        if (e.empty() || r.empty()) return false;
                        size_t j = 0;
                        for (wchar_t c : e) {
                            if (!hiraC(c)) continue;
                            while (j < r.size() && r[j] != c) ++j;
                            if (j == r.size()) return false;
                            ++j;
                        }
                        if (hiraC(e.front()) && e.front() != r.front()) return false;
                        if (hiraC(e.back()) && e.back() != r.back()) return false;
                        if (!hiraC(e.back()) && hiraC(r.back()) && !kanjiC(e.back())) return false;
                        return e.size() <= r.size();
                    };
                    static constexpr std::wstring_view kPartEnd = L"をがにではもとのへ";
                    for (size_t p = 2; p + 2 <= reading.size(); ++p) {
                        if (kPartEnd.find(reading[p - 1]) == std::wstring_view::npos) continue;
                        const std::wstring r1 = reading.substr(0, p), r2 = reading.substr(p);
                        size_t q = std::wstring::npos;
                        int nq = 0;
                        for (size_t k = 2; k + 1 <= eff.size(); ++k) {
                            if (eff[k - 1] != reading[p - 1] || !kanjiC(eff[k - 2])) continue;
                            if (k == eff.size() || !fits(std::wstring_view(eff).substr(0, k), r1) ||
                                !fits(std::wstring_view(eff).substr(k), r2)) continue;
                            q = k;
                            ++nq;
                        }
                        if (nq != 1) continue;
                        const std::wstring e1 = eff.substr(0, q), e2 = eff.substr(q);
                        std::wstring w;
                        // the second word, after the first one in this clause
                        size_t lr = 0;
                        const std::wstring pr1 = prevReading + r1;
                        if (ct.DecideSecond(prevContext + e1, r2, w, &lr, false, (homo127 & 32) ? &pr1 : nullptr) && w != e2) {
                            size_t common = 0;
                            while (common < w.size() && common < e2.size() && w[w.size() - 1 - common] == e2[e2.size() - 1 - common]) ++common;
                            size_t kanaTail = 0;
                            for (size_t k = w.size(); k-- > 0;) { if (!(hiraC(w[k]) || w[k] == L'ー')) break; ++kanaTail; }
                            bool kanjiHead = false;
                            for (size_t k = 0; k + common < e2.size(); ++k) kanjiHead = kanjiHead || kanjiC(e2[k]);
                            if (common >= kanaTail && common < w.size() && kanjiHead && !isHira(w)) {
                                promoteOrInsert(e1 + w, L"文脈");
                                return;
                            }
                        }
                        // the first word, before the second one in this clause
                        bool light = false;
                        if (ct.DecideFirst(r1, r2, w, &light) && w != e1 && !(light && statTuning.collocationLightGuard)) {
                            size_t head = 0;
                            while (head < e1.size() && kanjiC(e1[head])) ++head;
                            size_t whead = 0;
                            while (whead < w.size() && kanjiC(w[whead])) ++whead;
                            if (head > 0 && whead > 0 && e1.substr(head) == w.substr(whead)) {
                                promoteOrInsert(w + e2, L"文脈");
                                return;
                            }
                        }
                    }
                }
                // v1.2.8 (homo128 bit 64): both words of a row inside one clause with no particle between them
                // (きゅうかんたいおうは -> 急患対応は, しめいらんには -> 氏名欄には); see CollocationTable::DecideInner.
                if (!firstHit && !secondHit && (homo128 & 64) && reading.size() >= 4 && !isHira(eff)) {
                    std::wstring w;
                    if (ct.DecideInner(reading, eff, w) && w != eff) {
                        _polishRule = AddyTrust::Weak; promoteOrInsert(w, L"文脈");
                        return;
                    }
                }
                // v1.2.4: an adjacent row that names the rendering this clause already has stops the v1.2.1 topic
                // forms below (ウイルス対策ソフトの|期限が|切れそう: 期限 + 切れ is confirmed, so ウイルス + 起源 from the far
                // clause must not replace it). The '*' rows are still tried (see collocAgree above).
                const bool adjacentSame = ((secondHit || firstHit) && want == eff) && Tune(L"collocAgreeTopic", 1) != 0;
                // v1.2.4: the partner may stand one adverb / quantity clause further on
                // (仕様が|また|変わった, 校庭を|五周|走ってから, 写真を|たくさん|撮った).
                if (!firstHit && !funcPhrase && hasNext && Tune(L"collocSkip", 1) != 0 && hintsLive) {
                    size_t self = _clauseList.size();
                    for (size_t k = 0; k < _clauseList.size(); ++k) if (ThisClause134(k, reading)) { self = k; break; }
                    if (self + 2 < _clauseList.size()) {
                        static constexpr std::wstring_view kAdverbs[] = {
                            L"また", L"もう", L"まだ", L"すぐ", L"すぐに", L"よく", L"すこし", L"ちょっと", L"ぜんぶ", L"いつも", L"たくさん",
                            L"かなり", L"とても", L"すごく", L"やっと", L"ようやく", L"ずっと", L"もっと", L"きゅうに", L"さらに", L"いちど",
                            L"なんども", L"なんかいも", L"しっかり", L"ちゃんと", L"きちんと", L"ゆっくり", L"はやく", L"じぶんで",
                            L"みんなで", L"ひとりで", L"いっしょに", L"すでに", L"ほとんど", L"ぜんぜん", L"あまり", L"まったく", L"だいぶ",
                            L"けっこう", L"そろそろ", L"さっき", L"いま", L"きょう", L"あした", L"きのう", L"まいにち", L"まいあさ",
                            L"ときどき", L"たまに", L"いったん", L"とりあえず", L"じゅうぶん", L"すべて", L"はんぶん", L"いっぱい",
                            L"すっかり", L"うまく", L"ていねいに", L"ねんいりに", L"こまめに", L"ひさしぶりに", L"はじめて", L"あらためて"};
                        bool skippable = false;
                        for (auto a : kAdverbs) if (nextClause == a) { skippable = true; break; }
                        if (!skippable) {
                            // a quantity (五周, 二時間, 三回): the whole-sentence conversion wrote it with a numeral
                            if (const auto* h = HintAt134(self + 1)) {
                                skippable = !h->empty() &&
                                    std::wstring_view(L"一二三四五六七八九十百千数何半0123456789").find((*h)[0]) != std::wstring_view::npos &&
                                    h->size() <= 6 && !oneOf(L"をがはもにでのとへ", h->back());
                            }
                        }
                        bool light2 = false;
                        std::wstring want2;
                        if (skippable && ct.DecideFirst(reading, _clauseList[self + 2], want2, &light2) && want2 != eff) {
                            bool effHasKanji = false;
                            for (wchar_t c : eff) if (c >= 0x4E00 && c <= 0x9FFF) { effHasKanji = true; break; }
                            if (!(light2 && effHasKanji && statTuning.collocationLightGuard)) {
                                promoteOrInsert(want2, L"文脈");
                                return;
                            }
                        }
                    }
                }
                // v1.2.3 modifier form: a verb directly before the noun it modifies (とまった|やどは -> 泊まった).
                if (hasNext && ct.DecideByModifiedNoun(reading, nextClause, want, &lemRest) && want != eff &&
                    (sameForm(want) || (rebase(want, lemRest) && want != eff))) {
                    promoteOrInsert(want, L"文脈");
                    return;
                }
                // v1.2.3 sentence scope: rows marked '*' hold wherever the two words stand in the sentence.
                if (gCollocationOptions.star && hintsLive && _clauseList.size() >= 2 && !adjacentAgrees) {
                    size_t self = _clauseList.size();
                    for (size_t k = 0; k < _clauseList.size(); ++k) if (ThisClause134(k, reading)) { self = k; break; }
                    if (self < _clauseList.size()) {
                        std::vector<std::wstring> surfaces(_clauseList.size());
                        for (size_t k = 0; k < _clauseList.size(); ++k) {
                            if (const auto* h = HintAt134(k)) surfaces[k] = *h;
                        }
                        if (ct.DecideSecondStar(_clauseList, surfaces, self, want, &lemRest) && want != eff &&
                            (sameForm(want) || (rebase(want, lemRest) && want != eff))) {
                            _polishRule = AddyTrust::Star; promoteOrInsert(want, L"文脈");
                            return;
                        }
                        if (!funcPhrase && ct.DecideFirstStar(_clauseList, surfaces, self, want) && want != eff) {
                            _polishRule = AddyTrust::Star; promoteOrInsert(want, L"文脈");
                            return;
                        }
                    }
                }
                // Topic forms: the partner word stands elsewhere in the sentence (サッカーの…|かんせんした -> 観戦した).
                if (statTuning.collocationTopic && hintsLive && !_clauseList.empty() && !adjacentAgrees && !adjacentSame) {
                    size_t self = _clauseList.size();
                    for (size_t k = 0; k < _clauseList.size(); ++k) if (ThisClause134(k, reading)) { self = k; break; }
                    if (self < _clauseList.size()) {
                        // The clause right before this one is left to the adjacent form above, whose particle list is
                        // the evidence (家族の形態, but 家族に|携帯を).
                        if ((statTuning.collocationTopic & 1) && self >= 2) {
                            std::wstring soFar;
                            for (size_t k = 0; k + 1 < self; ++k) {
                                const std::wstring* hs = HintAt134(k);
                                soFar += hs ? *hs : _clauseList[k];
                            }
                            if (ct.DecideSecondTopic(soFar, reading, want) && want != eff) {
                                size_t common = 0;
                                while (common < want.size() && common < eff.size() &&
                                       want[want.size() - 1 - common] == eff[eff.size() - 1 - common]) ++common;
                                size_t kanaTail = 0;
                                for (size_t k = want.size(); k-- > 0;) {
                                    if (!((want[k] >= 0x3041 && want[k] <= 0x3096) || want[k] == L'ー')) break;
                                    ++kanaTail;
                                }
                                // The current rendering must be the same kind of word: the same okurigana / particle
                                // tail, and Kanji before it (いこう = 行こう is a verb form, not 以降 / 意向).
                                bool sameShape = common >= kanaTail && eff.size() > common;
                                for (size_t k = 0; sameShape && k + common < eff.size(); ++k) {
                                    wchar_t c = eff[k];
                                    if ((c >= 0x3041 && c <= 0x3096)) sameShape = false;
                                }
                                if (sameShape) {
                                    _polishRule = AddyTrust::Star; promoteOrInsert(want, L"文脈");
                                    return;
                                }
                            }
                        }
                        if ((statTuning.collocationTopic & 2) && !funcPhrase && self + 2 < _clauseList.size() &&
                            ct.DecideFirstTopic(reading, _clauseList, self + 2, want) && want != eff) {
                            promoteOrInsert(want, L"文脈");
                            return;
                        }
                    }
                }
                // v1.2.8 (topic128 bit 2): the topic of the sentence (TopicTable.h). No row joins this clause to its
                // neighbours, but a word elsewhere in the sentence belongs to one spelling of its reading and none to the
                // current one: 歯が痛くて…|きゅうかん|対応 -> 急患, 保険の…|ほしょう|内容 -> 保障, 台風…|きゅうしゅうに -> 九州に.
                if ((topic128 & 2) && !adjacentAgrees && !adjacentSame && !funcPhrase && !isHira(eff)) {
                    std::wstring w;
                    if (topicDecide(eff, w)) {
                        _polishRule = AddyTrust::Star; promoteOrInsert(w, L"文脈");
                        return;
                    }
                }
                // v1.2.8 (verb128 bit 4): case frame. No row names the noun before this verb, but the particle that
                // governs it still tells two spellings of one verb reading apart: 帰る never takes an object
                // (病院の予約を|かえる -> 変える; 光を|直接|電気に|かえる -> 変える, the を two clauses back), nor does 降る
                // (水を|ふって -> 振って). The profile is the lemma rows themselves, counted by stem reading, spelling and
                // particle: a spelling that no row joins to the particle gives way to the one many rows join to it.
                if ((verb128 & 4) && hintsLive && eff.size() >= 2 && isKanji(eff[0]) && !prevContext.empty()) {
                    struct CfEntry { std::wstring ss; wchar_t klass; int n[5]; int total; };
                    static const std::unordered_map<std::wstring, std::vector<CfEntry>> kFrames = [] {
                        std::unordered_map<std::wstring, std::vector<CfEntry>> m;
                        static constexpr std::wstring_view kP[5] = {L"を", L"が", L"に", L"で", L"へ"};
                        const size_t cnt = sizeof(kAddyCollocLemmas) / sizeof(kAddyCollocLemmas[0]);
                        for (size_t i = 1; i < cnt; ++i) {
                            const AddyCollocLemma& e = kAddyCollocLemmas[i];
                            if (e.klass == L'i' || !e.sr || !e.ss || !e.particles) continue;
                            std::wstring_view ps(e.particles);
                            size_t np = ps.empty() ? 0 : 1;
                            for (wchar_t c : ps) if (c == L'/') ++np;
                            if (np == 0 || np >= 6) continue; // the generic "any particle" rows say nothing
                            auto& vec = m[std::wstring(e.sr)];
                            CfEntry* ce = nullptr;
                            for (auto& x : vec) if (x.ss == e.ss && x.klass == e.klass) { ce = &x; break; }
                            if (!ce) { vec.push_back(CfEntry{ e.ss, e.klass, {0, 0, 0, 0, 0}, 0 }); ce = &vec.back(); }
                            ++ce->total;
                            size_t s = 0;
                            while (s <= ps.size()) {
                                size_t t = ps.find(L'/', s);
                                if (t == std::wstring_view::npos) t = ps.size();
                                const std::wstring_view tok = ps.substr(s, t - s);
                                for (int k = 0; k < 5; ++k) if (tok == kP[k]) ++ce->n[k];
                                s = t + 1;
                            }
                        }
                        return m;
                    }();
                    // Only the object particle を decides (が / に / で mark too many roles: 年末に買った, 定期的に変える,
                    // ポスターが貼ってあった). It is the one this clause follows, or one up to three clauses back with
                    // only bare nouns / adverbs (直接) and a goal noun + に (電気に) in between: AをBに変える.
                    int pidx = -1;
                    if (prevContext.size() >= 2 && prevContext.back() == L'を') pidx = 0;
                    if (pidx != 0) {
                        size_t self = _clauseList.size();
                        for (size_t k = 0; k < _clauseList.size(); ++k) if (ThisClause134(k, reading)) { self = k; break; }
                        for (size_t back = 1; self < _clauseList.size() && back <= 3 && back <= self; ++back) {
                            const std::wstring* hs = HintAt134(self - back);
                            if (!hs || hs->empty()) break;
                            if (hs->back() == L'を') { if (hs->size() >= 2) pidx = 0; break; }
                            size_t hira = 0;
                            for (wchar_t c : *hs) if (c >= 0x3041 && c <= 0x3096) ++hira;
                            const bool goal = hira == 1 && hs->size() >= 2 && hs->back() == L'に';
                            if (hira != 0 && !goal) break;
                        }
                    }
                    // Not an adverb that looks like a verb form (人間ドックを|はじめて|受けてみた: 初めて).
                    if (pidx == 0) {
                        uint32_t cnt = 0;
                        const AddyStatToken* toks = _mappedStat.Lookup(reading, cnt);
                        for (uint32_t k = 0; toks && k < cnt; ++k) {
                            const uint8_t g = _mappedStat.GroupOf(toks[k].lid);
                            if ((g == MappedStatDict::G_ADVERB || g == MappedStatDict::G_CONJ) && _mappedStat.Surface(toks[k]) == eff) { pidx = -1; break; }
                        }
                    }
                    if (pidx >= 0) {
                        const size_t maxStem = std::min<size_t>(reading.size() - 1, 6);
                        for (size_t len = maxStem; len >= 1; --len) {
                            auto it = kFrames.find(reading.substr(0, len));
                            if (it == kFrames.end()) continue;
                            const std::wstring_view rest = std::wstring_view(reading).substr(len);
                            const CfEntry* cur = nullptr;
                            for (const auto& x : it->second) {
                                if (CollocationTable::ConjOk(x.klass, rest, len) && startsWith(eff, x.ss) && eff.size() > x.ss.size() &&
                                    (!cur || x.ss.size() > cur->ss.size())) cur = &x;
                            }
                            if (!cur) continue;
                            // (... nor at the start of the clause: 寝返りを|はじめてした日 = 初めて + した)
                            bool adverb = false;
                            for (size_t j = 1; j <= 3 && j <= rest.size() && !adverb; ++j) {
                                if (cur->ss.size() + j > eff.size()) break;
                                uint32_t cnt = 0;
                                const AddyStatToken* toks = _mappedStat.Lookup(reading.substr(0, len + j), cnt);
                                const std::wstring head = eff.substr(0, cur->ss.size() + j);
                                for (uint32_t k = 0; toks && k < cnt; ++k) {
                                    const uint8_t g = _mappedStat.GroupOf(toks[k].lid);
                                    if ((g == MappedStatDict::G_ADVERB || g == MappedStatDict::G_CONJ) && _mappedStat.Surface(toks[k]) == head) { adverb = true; break; }
                                }
                            }
                            if (adverb) break;
                            int curN = 0, curTotal = 0;
                            const CfEntry* alt = nullptr;
                            int altN = 0, secondN = 0;
                            for (const auto& x : it->second) {
                                if (!CollocationTable::ConjOk(x.klass, rest, len)) continue;
                                if (x.ss == cur->ss) { curN += x.n[pidx]; curTotal += x.total; continue; }
                                if (x.n[pidx] > altN) { secondN = altN; altN = x.n[pidx]; alt = &x; }
                                else if (x.n[pidx] > secondN) secondN = x.n[pidx];
                            }
                            const int need = Tune(L"frameMin", 8);
                            if (alt && curN == 0 && curTotal >= need && altN >= need && altN >= 2 * secondN) {
                                const std::wstring w2 = alt->ss + eff.substr(cur->ss.size());
                                if (w2 != eff) { promoteOrInsert(w2, L"文脈"); return; }
                            }
                            break;
                        }
                    }
                }
            }
        }

        // S. Sentence-context hint: the whole-sentence conversion (MS-IME's, or Addy's own Viterbi when MS-IME is
        //    off / did not segment) of exactly this clause, recorded by SegmentIntoClauses(). Addy's own
        //    curated sources (trending / net slang / mixed EN) keep #1; everything else defers to sentence context.
        (void)useMsIme;
        // A symbol / emoji hint (✅して for ちぇっくして, ±の for すうがくの) is never sentence context either.
        if (hint && HasSymbolChar(*hint)) hint = nullptr;
        // A forced-Katakana hint for a conjugated native word (アイテル for 空いてる) is not sentence context.
        if (hint && IsPureKatakanaWord(*hint) && !HasLoanwordMarker(*hint) &&
            (endsWith(reading, L"てる") || endsWith(reading, L"てた") || endsWith(reading, L"ます") ||
             endsWith(reading, L"ました") || endsWith(reading, L"ません") || endsWith(reading, L"でした"))) {
            // (not たい/ない/い: ネクタイ, ハワイ are real loanwords)
            // v1.2.3: ... and neither is a Katakana word the model has in its dictionary (ホテル for ほてる:
            // 那覇空港から|ホテル|までは came out as 火照る).
            bool modelWord = false;
            if (_mappedStat.IsOpen()) {
                uint32_t cnt = 0;
                const AddyStatToken* toks = _mappedStat.Lookup(reading, cnt);
                for (uint32_t k = 0; k < cnt && !modelWord; ++k) {
                    modelWord = toks[k].cost <= 6500 && _mappedStat.Surface(toks[k]) == *hint;
                }
            }
            if (!modelWord) hint = nullptr;
        }
        if (hint) {
            if (!hint->empty() && *hint == top.text) { // both engines agree
                if (_clauseList.size() == 1 && CuratedOn(64)) {
                    const std::wstring lone = LoneWord1210(reading, *hint, top.text, prevContext);
                    if (!lone.empty() && lone != top.text) promoteOrInsert(lone, L"文脈");
                }
                return;
            }
            if (hint && !hint->empty()) {
                bool addySpecial = (top.annotation == L"流行・ネット" || top.annotation == L"ネット・動画" ||
                                    top.annotation == L"日英混合") ||
                                   (_clauseList.size() == 1 && CuratedOn(4) && KeepsCuratedName1210(reading, top, *hint, _soloReplaced)) ||
                                   (_clauseList.size() == 1 && !_soloReplaced && CuratedOn(256) && KeepsOwnWord1210(reading, top.text, *hint));
                if (!addySpecial && _clauseList.size() == 1 && CuratedOn(64)) {
                    const std::wstring lone = LoneWord1210(reading, *hint, top.text, prevContext);
                    if (!lone.empty()) { promoteOrInsert(lone, L"文脈"); return; }
                }
                // (Measured on the 962-sentence simulation: gating the hint by Addy's LM/natural-Hiragana confidence,
                //  by "unconverted hint", or by a 2-of-3 vote with MS-IME's isolated-clause result all LOST accuracy;
                //  the sentence context wins far more often than it misleads.)
                if (!addySpecial) {
                    size_t k = findText(*hint);
                    if (k < result.size()) promote(k);
                    else result.insert(result.begin(), CandidateItem{ *hint, L"文脈", false, false, false, false });
                    return;
                }
            }
        }

        // A. te-form + subsidiary verb -> Hiragana (起きます/降ります/置いた/見る/包ね -> おきます/おります/おいた/みる/くるね)
        if (prevContext.size() >= 2) {
            wchar_t last = prevContext.back();
            wchar_t prev = prevContext[prevContext.size() - 2];
            bool teForm = (last == L'て') || (last == L'で' && (prev == L'ん' || prev == L'い'));
            if (teForm && IsSubsidiaryVerbReading(reading)) {
                size_t k = findText(reading);
                if (k < result.size()) promote(k);
                else result.insert(result.begin(), CandidateItem{ reading, L"補助動詞", false, false, false, false });
                return;
            }
        }

        // B. 御 + word when the お/ご spelling is also offered (御世話に/御連絡します/御指摘 -> お世話に/ご連絡します/ご指摘)
        if (top.text.size() >= 2 && top.text[0] == L'御' && (reading[0] == L'お' || reading[0] == L'ご')) {
            size_t k = findText(std::wstring(1, reading[0]) + top.text.substr(1));
            if (k < result.size()) { promote(k); return; }
        }

        // C. Never commit an emoji as the #1 of a kana clause when a word candidate exists (⛓️‍💥 -> 壊れた,
        //    10k sim: ✅して / ±の / ℃を from the lattice -> チェックして / 数学の / 単位を)
        if (top.annotation.find(L"絵文字") != std::wstring::npos || (reading.size() >= 3 && HasSymbolChar(top.text))) {
            for (size_t k = 1; k < result.size(); ++k) {
                const auto& c = result[k];
                if (c.annotation.find(L"絵文字") == std::wstring::npos && c.annotation.find(L"記号") == std::wstring::npos &&
                    !IsSymbolOnly(c.text) && !HasSymbolChar(c.text)) { promote(k); return; }
            }
        }

        // D. Forced Katakana of a conjugated native phrase (シマス/アリマス/シテル/ツクヨ) -> first non-Katakana candidate
        if (IsPureKatakanaWord(top.text) && !HasLoanwordMarker(top.text) && MappedJpDict::ReadingLooksInflected(reading)) {
            for (size_t k = 1; k < result.size(); ++k) {
                const auto& c = result[k];
                if (!IsPureKatakanaWord(c.text) && !IsSymbolOnly(c.text) && c.annotation.find(L"絵文字") == std::wstring::npos) {
                    promote(k); return;
                }
            }
        }
    }

    // v1.2.10 (curated1210 bit 64): one word or clause typed alone, where the model's most probable text is not what people
    // mean by it. Empty = the model's text stays.
    //  - the fuller okurigana (売り上げ, 開き, 届けを, 立ち会い) before the shortened one (売上, 開, 届を, 立会), except the words
    //    that are written without it by the official rules (隣, 畳, 話, 取扱説明書, 書留, 受付, 割引, 立入禁止)
    //  - everyday words: 地震 not 自信 / 自身, 口座 not 講座, 買って not 勝手, 年を not 都市を, 皿 not 更 ...
    static bool FullerOkurigana1210(const std::wstring& a, const std::wstring& b) { // a = b plus Hiragana
        static constexpr std::wstring_view kNoun = L"謡虞趣氷印帯畳卸煙恋志次隣富恥話光舞折係組肥並巻割";
        static constexpr std::wstring_view kSet[] = {
            L"取扱説明", L"取扱所", L"取扱注意", L"取締役", L"取次", L"取引", L"関取", L"頭取", L"受取", L"書留", L"立入禁止", L"請書", L"請負", L"仕入先", L"早割", L"割増", L"割引", L"割合", L"役割",
            L"掛金", L"振込", L"振替", L"振出人", L"申込書", L"申込先", L"見積書", L"受付", L"気付", L"番付", L"日付", L"作付", L"貸付金", L"借入金", L"繰越金", L"積立", L"売上高", L"差出人", L"支払",
            L"手続", L"手当", L"建物", L"踏切", L"切手", L"切符", L"植木", L"組合", L"場合", L"歩合", L"試合", L"待合室", L"入口", L"消印", L"小包", L"売値", L"買値", L"仲買", L"両替", L"乗換", L"乗組員",
            L"引受人", L"引換券", L"代金引換", L"奥書", L"木立", L"子守", L"献立", L"座敷", L"屋敷", L"字引", L"羽織", L"葉巻", L"番組", L"水引", L"物置", L"物語", L"夕立", L"合図", L"合間", L"置物",
            L"織物", L"敷物", L"貸家", L"敷石", L"敷地", L"立場", L"並木", L"巻紙", L"絵巻", L"浮世絵", L"仕立屋", L"祇園祭", L"葵祭", L"時代祭" };
        auto kanji = [](wchar_t c) { return c >= 0x4E00 && c <= 0x9FFF; };
        if (a.size() <= b.size() || b.empty() || a[0] != b[0]) return false;
        // the added kana end like a verb stem (売り, 届け, 終わり) or are the ろ of 後ろ: no particle (物部の), no plain verb (学ぶ), and
        // not behind 通, 祭, 舞 (a street, 天神祭, 獅子舞)
        auto stemEnd = [](wchar_t c) { return std::wstring_view(L"いきぎしじちにびみりえけげせぜてでねべめれ").find(c) != std::wstring_view::npos; };
        size_t j = 0, at = 0; // at = how much of b stands before the first added character
        wchar_t added = 0;
        for (wchar_t c : a) {
            if (j < b.size() && b[j] == c) {
                if (added && !stemEnd(added) && !(added == L'ろ' && b[j - 1] == L'後')) return false;
                added = 0;
                ++j;
                continue;
            }
            if (!(c >= 0x3041 && c <= 0x3096) || !j) return false;
            if (std::wstring_view(L"通祭舞").find(b[j - 1]) != std::wstring_view::npos) return false;
            if (!at) at = j;
            added = c;
        }
        if (added && !stemEnd(added) && !(added == L'ろ' && b.back() == L'後')) return false;
        if (j != b.size() || !at || !kanji(b[at - 1])) return false;
        if (kNoun.find(b[at - 1]) != std::wstring_view::npos && (at < 2 || !kanji(b[at - 2])) && (at >= b.size() || !kanji(b[at]))) return false;
        for (const auto& s : kSet) if (b.find(s) != std::wstring::npos) return false;
        return true;
    }
    std::wstring LoneWord1210(const std::wstring& reading, const std::wstring& hint, const std::wstring& top, const std::wstring& left) const {
        if (FullerOkurigana1210(top, hint) && FitsReading1210(top, reading)) return top;
        const wchar_t last = left.empty() ? 0 : left.back();
        const bool start = left.empty() || std::wstring_view(L"、。！？!?「（").find(last) != std::wstring_view::npos;
        const bool noun = (last >= 0x4E00 && last <= 0x9FFF) || (last >= 0x30A1 && last <= 0x30FC) || (last >= L'0' && last <= L'9') || last == L'々';
        auto starts = [](const std::wstring& s, std::wstring_view p) { return std::wstring_view(s).substr(0, p.size()) == p; };
        // `from` typed as `r`, alone (p = 0) or with a particle (p = 1); s = 1: only when nothing was typed before it
        struct Row { std::wstring_view r, from, to; int p, s; };
        static constexpr Row kRows[] = {
            {L"もっとも", L"もっとも", L"最も", 0, 0}, {L"さっそく", L"さっそく", L"早速", 0, 0}, {L"たしかに", L"たしかに", L"確かに", 0, 0},
            {L"さいど", L"サイド", L"再度", 0, 0}, {L"はち", L"蜂", L"八", 0, 0}, {L"とし", L"都市", L"年", 0, 0}, {L"としを", L"都市を", L"年を", 0, 0},
            {L"かって", L"勝手", L"買って", 0, 1}, {L"ほんの", L"ほんの", L"本の", 0, 1}, {L"かえる", L"変える", L"帰る", 0, 1},
            {L"かえると", L"変えると", L"帰ると", 0, 1}, {L"かえって", L"かえって", L"帰って", 0, 1}, {L"じしん", L"自信", L"地震", 0, 1},
            {L"じしん", L"自身", L"地震", 1, 1}, {L"こうざ", L"講座", L"口座", 1, 1}, {L"さんまん", L"散漫", L"三万", 0, 0},
            {L"いらない", L"要らない", L"いらない", 0, 0}, {L"ほしい", L"欲しい", L"ほしい", 0, 1}, {L"あきない", L"商い", L"飽きない", 0, 0},
            {L"しない", L"市内", L"しない", 0, 0}, {L"つきを", L"つきを", L"月を", 0, 1}, {L"すぎると", L"すぎると", L"過ぎると", 0, 1},
            {L"さとう", L"佐藤", L"砂糖", 0, 1}, {L"さとうを", L"佐藤を", L"砂糖を", 0, 0}, {L"もと", L"本", L"元", 1, 0},
            {L"なんだい", L"難題", L"何台", 0, 0}, {L"かみ", L"上", L"紙", 0, 1}, {L"きょうだい", L"京大", L"兄弟", 1, 1},
            {L"とうとう", L"等々", L"とうとう", 0, 0}, {L"はちまん", L"八幡", L"八万", 0, 1}, {L"かい", L"海", L"会", 1, 0}, {L"いちりつ", L"市立", L"一律", 1, 0}, {L"さが", L"性", L"差が", 0, 1}, {L"きると", L"キルト", L"切ると", 0, 0}, {L"くだり", L"行", L"下り", 1, 0}};
        static constexpr std::wstring_view kPart[] = {L"", L"を", L"が", L"は", L"も", L"に", L"で", L"の", L"と", L"へ", L"から", L"まで", L"より", L"って", L"では", L"には"};
        for (const Row& w : kRows) {
            if ((w.s && !start) || !starts(reading, w.r) || !starts(hint, w.from)) continue;
            const std::wstring_view rest = std::wstring_view(reading).substr(w.r.size());
            if (std::wstring_view(hint).substr(w.from.size()) != rest) continue;
            bool ok = rest.empty();
            if (w.p) for (const auto& q : kPart) ok |= rest == q;
            if (ok) return std::wstring(w.to) + std::wstring(rest);
        }
        if (reading == L"さん" && hint == L"さん") { // 三, unless a person stands before it (魚屋|さん, 田中|さん)
            const std::wstring l = left.size() > 4 ? left.substr(left.size() - 4) : left;
            const bool person = last && std::wstring_view(L"屋客者優主隣人家士師員長母父兄姉").find(last) != std::wstring_view::npos;
            if (!person && !(noun && _mappedUse.IsOpen() && _mappedUse.Cost(l + L"さん", false, false) + 2.0 < _mappedUse.Cost(l + L"三", false, false))) return L"三";
        }
        if (starts(reading, L"さら") && starts(hint, L"更") && reading.size() == hint.size() + 1 && (reading.size() == 2 || std::wstring_view(L"をがはもでとのへ").find(reading[2]) != std::wstring_view::npos))
            return L"皿" + reading.substr(2);
        if (start && starts(reading, L"でな") && starts(hint, L"でな")) return L"出" + hint.substr(1); // 出ない, 出なかった
        if (starts(reading, L"うしろ") && hint[0] == L'後' && (hint.size() < 2 || hint[1] != L'ろ')) return L"後ろ" + hint.substr(1);
        if (starts(reading, L"いこう") && starts(hint, L"行こう") && last && std::wstring_view(L"時日月年度代半分期").find(last) != std::wstring_view::npos)
            return L"以降" + hint.substr(3);
        if (starts(reading, L"いがい") && starts(hint, L"意外") && noun) return L"以外" + hint.substr(2);
        if (starts(reading, L"いがい") && starts(hint, L"以外") && start && reading.size() == 4 && (reading[3] == L'に' || reading[3] == L'と' || reading[3] == L'な')) return L"意外" + hint.substr(2);
        if (starts(reading, L"こく") && hint[0] == L'石' && !(last && std::wstring_view(L"一二三四五六七八九十百千万0123456789").find(last) != std::wstring_view::npos) &&
            (reading.size() == 2 || std::wstring_view(L"をがはもでとの").find(reading[2]) != std::wstring_view::npos)) return L"コク" + hint.substr(1);
        return {};
    }

    // v1.2.10 (curated1210 bit 64), runs last. Odd spellings: 一週間位 -> 一週間くらい, 念の為 -> 念のため, とり方 -> 取り方, 夜もの -> よるもの,
    // いい is not 良い, 五時すぎ -> 五時過ぎ, 先方宛の -> 先方宛ての. And 子供 stays the spelling of こども as before: the example texts write
    // 子ども, the rules and the user's own earlier texts have 子供, and the two would alternate from sentence to sentence. Other words
    // with two correct spellings (ごみ, 頃, 明後日, 入口, 付ける) are a matter of taste and are left alone.
    void ApplyNotation1210b(const std::wstring& reading, const std::wstring& prevContext, std::vector<CandidateItem>& result) const {
        if (result.empty() || reading.empty() || !CuratedOn(64)) return;
        const CandidateItem& top = result[0];
        if (top.isUserWord || top.isAutoEnglish || top.annotation == L"学習" || top.annotation == L"連想学習") return;
        std::wstring t = top.text;
        auto rep = [&](std::wstring_view has, std::wstring_view from, std::wstring_view to) {
            if (reading.find(has) == std::wstring::npos) return;
            for (size_t q = t.find(from); q != std::wstring::npos; q = t.find(from, q + to.size())) t.replace(q, from.size(), to);
        };
        auto in = [](std::wstring_view set, wchar_t c) { return c && set.find(c) != std::wstring_view::npos; };
        if (t.find(L"子ども食堂") == std::wstring::npos && t.find(L"子ども手当") == std::wstring::npos && t.find(L"子ども図書館") == std::wstring::npos) rep(L"こども", L"子ども", L"子供");
        rep(L"ねんのため", L"念の為", L"念のため");
        rep(L"とりかた", L"とり方", L"取り方");
        rep(L"よるもの", L"夜もの", L"よるもの");
        rep(L"こちょうらん", L"コチョウラン", L"胡蝶蘭");
        rep(L"おあいし", L"お愛し", L"お会いし");
        // a country's name typed in full is not its short form (いぎりす: 英, あめりか: 米国)
        struct Land { std::wstring_view r, k; wchar_t s; };
        static constexpr Land kLand[] = {{L"いぎりす", L"イギリス", L'英'}, {L"あめりか", L"アメリカ", L'米'}, {L"ふらんす", L"フランス", L'仏'},
                                         {L"ろしあ", L"ロシア", L'露'}, {L"いたりあ", L"イタリア", L'伊'}, {L"おーすとらりあ", L"オーストラリア", L'豪'}};
        for (const Land& c : kLand) {
            if (reading.find(c.r) == std::wstring::npos || t.find(c.k) != std::wstring::npos) continue;
            const size_t q = t.find(c.s);
            if (q == std::wstring::npos || (q > 0 && t[q - 1] >= 0x4E00 && t[q - 1] <= 0x9FFF)) continue;
            const std::wstring u = t.substr(0, q) + std::wstring(c.k) + t.substr(q + (q + 1 < t.size() && t[q + 1] == L'国' ? 2 : 1));
            if (FitsReading1210(u, reading)) t = u;
        }
        if (reading.compare(0, 2, L"いい") == 0 && t.compare(0, 2, L"良い") == 0) t.replace(0, 1, L"い");
        for (size_t q = 0; q < t.size(); ++q) {
            const wchar_t before = q > 0 ? t[q - 1] : (prevContext.empty() ? 0 : prevContext.back()), after = q + 1 < t.size() ? t[q + 1] : 0;
            if (t[q] == L'位' && in(L"間日年月時分人個回枚本円度割倍半秒歳杯", before)) {
                if (reading.find(L"くらい") != std::wstring::npos) t.replace(q, 1, L"くらい");
                else if (reading.find(L"ぐらい") != std::wstring::npos) t.replace(q, 1, L"ぐらい");
            } else if (t[q] == L'宛' && reading.find(L"あて") != std::wstring::npos && in(L"のだをにで", after)) {
                t.replace(q, 1, L"宛て");
            } else if (t.compare(q, 2, L"すぎ") == 0 && in(L"時分月日年代", before)) {
                t.replace(q, 1, L"過");
            }
        }
        if (t == top.text) return;
        for (size_t k = 1; k < result.size(); ++k) {
            if (result[k].text != t) continue;
            CandidateItem it = std::move(result[k]);
            result.erase(result.begin() + (std::ptrdiff_t)k);
            result.insert(result.begin(), std::move(it));
            return;
        }
        result.insert(result.begin(), CandidateItem{ t, L"表記", false, false, false, false });
    }

    // v1.2.10 (curated1210 bit 256): a name typed alone that Addy's own dictionary puts first (岐阜, 近畿, 信州, 三宅, also 岐阜の) stays
    // before a common noun of the same reading (義父, 禁忌, 侵襲, 宮家) that the model and the texts find only a little more probable.
    bool KeepsOwnWord1210(std::wstring_view r, std::wstring_view a, std::wstring_view h) const {
        while (r.size() > 2 && a.size() > 1 && h.size() > 1 && a.back() == h.back() && a.back() == r.back()) { r.remove_suffix(1); a.remove_suffix(1); h.remove_suffix(1); }
        if (!_mappedUse.IsOpen() || r.size() < 2 || a.empty() || h.empty() || a == h) return false;
        uint32_t cnt = 0;
        const AddyStatToken* toks = _mappedStat.Lookup(r, cnt);
        int best[2] = {1 << 29, 1 << 29};
        bool name[2] = {};
        for (uint32_t k = 0; toks && k < cnt; ++k) {
            const auto s = _mappedStat.Surface(toks[k]);
            const int i = s == a ? 0 : s == h ? 1 : -1;
            if (i < 0) continue;
            const int c = toks[k].cost + _mappedStat.Conn(0, toks[k].lid) + _mappedStat.Conn(toks[k].rid, 0);
            if (c < best[i]) { best[i] = c; name[i] = _mappedStat.GroupOf(toks[k].lid) == MappedStatDict::G_PROPER; }
        }
        if (best[0] >= (1 << 29) || best[1] >= (1 << 29)) return false;
        const int margin = name[0] && !name[1] ? Tune(L"soloName", 500) : Tune(L"soloStay", 0);
        return margin > 0 && best[0] - best[1] + (_mappedUse.Cost(std::wstring(a), false, false) - _mappedUse.Cost(std::wstring(h), false, false)) * 5.0 * Tune(L"soloWeight", 20) <= margin;
    }

    // Can the name be read as `reading`? Like FitsReading1210, but signs (・ ! *) are silent, a run of Latin letters and digits is
    // one unit, up to three letters stand for no more than three Kana each (DbD = でぃーびーでぃー, not でっどばいでいらいと), and the
    // reading may be only the beginning of the name.
    static bool NameFits1210(const std::wstring& name, const std::wstring& reading) {
        const size_t n = reading.size();
        if (name.empty() || n == 0 || n > 80) return false;
        auto hira = [](wchar_t c) -> wchar_t { return (c >= 0x30A1 && c <= 0x30F6) ? (wchar_t)(c - 0x60) : c; };
        auto latin = [](wchar_t c) { return (c >= L'0' && c <= L'9') || (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z'); };
        std::vector<char> at(n + 1, 0), next;
        at[0] = 1;
        for (size_t i = 0; i < name.size();) {
            const wchar_t c = name[i];
            const bool kana = (c >= 0x3041 && c <= 0x3096) || (c >= 0x30A1 && c <= 0x30F6) || c == L'ー';
            const bool kanji = (c >= 0x4E00 && c <= 0x9FFF) || c == L'々';
            size_t j = i + 1, most = n;
            if (latin(c)) {
                while (j < name.size() && (latin(name[j]) || name[j] == L' ' || name[j] == L'.' || name[j] == L'-' || name[j] == L'\'' || name[j] == L'&')) ++j;
                if (j - i <= 3) most = 3 * (j - i);
            } else if (!kana && !kanji) { ++i; continue; }
            next.assign(n + 1, 0);
            for (size_t p = 0; p < n; ++p) {
                if (!at[p]) continue;
                if (kana) { if (hira(c) == reading[p]) next[p + 1] = 1; }
                else for (size_t q = p + 1; q <= n && q <= p + most; ++q) next[q] = 1;
            }
            at.swap(next);
            i = j;
            if (at[n]) return true;
        }
        return false;
    }

    // v1.2.10 (curated1210 bit 4): a word typed alone whose #1 is a name in Latin letters (Windows, Claude, NATO, WOWOW, also
    // Googleの) where the model only has the Katakana transliteration, a group's name (乃木坂46 / 乃木坂) or a net name the model
    // has no word for (葛葉 / クズは): the name stays. Everyday Katakana words (ソニー, ルビー, デルタ) and abbreviations of a
    // reading typed in full (GW for ごーるでんうぃーく) do not.
    // (`replaced` = the model clearly beat Addy's own word: then only a net name it can but put together stays.)
    bool KeepsCuratedName1210(const std::wstring& reading, const CandidateItem& top, const std::wstring& hint, bool replaced) const {
        const std::wstring& a = top.text;
        if (a.empty() || hint.empty() || a == hint || top.annotation == L"連想" || top.annotation == L"文脈") return false;
        const bool person = top.annotation == L"YouTuber" || top.annotation == L"VTuber";
        const bool net = person || top.annotation.compare(0, 3, L"ネット") == 0;
        if (replaced && !(net && reading.size() >= 4 && CuratedOn(128))) return false;
        if (reading == L"よあそび") return true; // YOASOBI
        size_t pre = 0, suf = 0;
        while (pre < a.size() && pre < hint.size() && a[pre] == hint[pre]) ++pre;
        while (suf + pre < a.size() && suf + pre < hint.size() && a[a.size() - 1 - suf] == hint[hint.size() - 1 - suf]) ++suf;
        const std::wstring_view x = std::wstring_view(a).substr(pre, a.size() - pre - suf);
        const std::wstring_view y = std::wstring_view(hint).substr(pre, hint.size() - pre - suf);
        if (y.empty() && !x.empty() && pre == hint.size()) { // 乃木坂46 / 乃木坂, ハイキュー!! / ハイキュー
            bool sign = true;
            for (wchar_t c : x) if (!((c >= L'0' && c <= L'9') || c == L'!')) sign = false;
            if (sign) return true;
        }
        if (y.empty() && !(net && CuratedOn(128))) return false;
        bool latin = false, latinOnly = true, kata = true;
        for (wchar_t c : x) {
            if ((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z')) latin = true;
            else if (!((c >= L'0' && c <= L'9') || std::wstring_view(L" .+-/!'&").find(c) != std::wstring_view::npos)) latinOnly = false;
        }
        for (wchar_t c : y) if (!((c >= 0x30A1 && c <= 0x30FA) || c == L'ー' || c == L'・')) { kata = false; break; }
        if (latin && latinOnly && kata && !y.empty() && !replaced) {
            if (pre + suf > 0 && x != L"iPhone" && x != L"iPad") { // the model has the whole as a word (スイッチオン, ラインアップ)
                uint32_t cnt = 0;
                const AddyStatToken* toks = _mappedStat.Lookup(reading, cnt);
                for (uint32_t k = 0; k < cnt; ++k) if (_mappedStat.Surface(toks[k]) == hint) return false;
            }
            static constexpr std::wstring_view kEveryday[] = {
                L"ソニー", L"ルビー", L"アーク", L"ノード", L"ビュー", L"ピクセル", L"ランウェイ", L"デルタ", L"ビー", L"フェンネル", L"ゼータ",
                L"リジェクト", L"トランスフォーマー", L"ビスマス", L"ラドン", L"エポ", L"アイリス", L"ピート", L"ナフタ", L"プレミア", L"ビート", L"パース", L"ウェブ", L"ファックス", L"ビザ", L"パス", L"パーティー"};
            for (const auto& e : kEveryday) if (y == e) return false;
            return CuratedOn(128) ? NameFits1210(a, reading) : !(x.size() <= 3 && y.size() >= 6);
        }
        if (net) {
            bool kanji = false, other = false;
            for (wchar_t c : a) { if (c >= 0x4E00 && c <= 0x9FFF) kanji = true; else if (c < 0x3041) other = true; }
            uint32_t cnt = 0;
            const AddyStatToken* toks = _mappedStat.Lookup(reading, cnt);
            // (a full name the net dictionary has as a whole, 加藤純一, also before another one the model knows, 加藤潤一)
            if (!(person && kanji && reading.size() >= 7 && CuratedOn(128)))
                for (uint32_t k = 0; k < cnt; ++k) if (_mappedStat.Surface(toks[k]) == hint && toks[k].cost < Tune(L"soloNetRare", 6000)) return false; // (a rare one does not count)
            if (kanji && !other && !replaced) return true;
            // curated1210 bit 128: any other name whose spelling covers the reading as it was typed or goes on after it (らっだぁ,
            // King Gnu, まいぜんシスターズ, アキ・ローゼンタール for あきろーぜ, not ゼンゼロ for ぜんれすぞーんぜろ), too: the model can only
            // put it together (ラッだぁ, 金の|自動が, 枚|前, 秋|ローゼ).
            return CuratedOn(128) && NameFits1210(a, reading);
        }
        return false;
    }

    // v1.2.10 (ADDY_TUNE seg1210 bit 128; 7.12b in Convert). A plain form + みたい is the auxiliary (合わなかった|みたい): the topic
    // of the sentence (薬, 映画) does not make it 診たい / 見たい. Only where the sentence conversion says so too (also from
    // また|見たい). User, learned, trending, net and mixed candidates are never replaced.
    void ApplySeg1210(const std::wstring& reading, const std::wstring& prevContext, std::vector<CandidateItem>& result) {
        if (reading.compare(0, 3, L"みたい") != 0 || result.empty() || prevContext.empty() || !_mappedStat.IsOpen()) return;
        if (!(Tune(L"seg1210", 0x7fffffff) & 128)) return;
        const CandidateItem& top = result[0];
        if (top.isUserWord || top.isLearned || top.annotation == L"流行・ネット" || top.annotation == L"ネット・動画" || top.annotation == L"日英混合") return;
        if (std::wstring_view(L"たいるうくぐすつぬぶむ").find(prevContext.back()) == std::wstring_view::npos) return;
        if (_clauseHints.empty() || _clauseList.size() < 2 || GetTickCount64() - _clauseHintsTick >= 120000) return;
        const std::wstring* hint = CurrentHint134(reading);
        if (!hint || *hint == top.text || hint->compare(0, 3, L"みたい") != 0) return;
        size_t k = 1;
        while (k < result.size() && result[k].text != *hint) ++k;
        if (k < result.size()) {
            CandidateItem it = std::move(result[k]);
            result.erase(result.begin() + (std::ptrdiff_t)k);
            result.insert(result.begin(), std::move(it));
        } else {
            result.insert(result.begin(), CandidateItem{ *hint, L"文脈", false, false, false, false });
        }
    }

    // v1.2.10 (ADDY_TUNE learn1210, bits; 0 = as v1.2.9): personal learning (LearnedPrefs.h). 1 = only a choice from the list is
    // learned; learned text is no word of the sentence any more, the finished clause is corrected with it instead. 2 = the
    // words around may speak against it (今日は暑い does not make お茶が暑い). 4 = a clause typed alone takes the last choice for its
    // whole reading. 8 = what was chosen but does not fit comes second. 16 = also record what was accepted as shown.
    bool Learn1210(int bit) const { return _mappedStat.IsOpen() && (Tune(L"learn1210", 0x7fffffff & ~16) & bit) != 0; }

    // The words of clause `reading` written as `text`, as the model reads them (empty: it cannot write it).
    std::vector<StatWord> WordsOf1210(const std::wstring& reading, const std::wstring& text) const {
        StatResult r, path;
        StatLattice lat;
        if (!StatDecode(reading, r, lat, false)) return {};
        if (r.Text() == text) return r.words;
        return lat.ConstrainedCost(0, reading.size(), text, &path) < StatLattice::kInf ? path.words : std::vector<StatWord>();
    }
    uint8_t Group1210(const StatWord& w) const { return _mappedStat.GroupOf(w.lid); }
    // Is `text` a way to write `reading`, not something it only stands for (おせわ: お世話になっております, ほし: ★)?
    bool Spells1210(const std::wstring& reading, const std::wstring& text) const {
        if (!WordsOf1210(reading, text).empty()) return true;
        std::vector<MappedCandEntry> mc;
        if (_mappedJp.IsOpen() && GetDictionary().Japanese().Lookup(reading, mc, 32)) for (const auto& m : mc) if (m.text == text) return true;
        return AddyLearn::KanaFit(reading, text) || (reading.size() >= 3 && AddyLearn::AllLatin(text));
    }
    bool Writes1210(std::wstring_view reading, const std::wstring& text, uint8_t group, std::wstring_view now = {}, std::wstring_view ending = {}) const { // is there such a word? (now + ending: and is it about as common as this one?)
        uint32_t cnt = 0;
        const AddyStatToken* toks = _mappedStat.Lookup(std::wstring(reading), cnt);
        int a = 1 << 20, b = 1 << 20;
        const std::wstring other = std::wstring(now) + std::wstring(ending);
        for (uint32_t i = 0; toks && i < cnt; ++i) {
            if (_mappedStat.GroupOf(toks[i].lid) != group) continue;
            const std::wstring_view s = _mappedStat.Surface(toks[i]);
            if (s == text) a = std::min(a, (int)toks[i].cost);
            if (s == other) b = std::min(b, (int)toks[i].cost);
        }
        return a < (1 << 20) && (now.empty() || b == 1 << 20 || a <= b + 1500);
    }

    // One choice (clause `reading`: not `from` but `to`) -> the words it is about.
    AddyLearn::Prefer MakePrefer1210(const std::wstring& reading, const std::wstring& to, const std::wstring& from) const {
        using namespace AddyLearn;
        Prefer p;
        if (!Spells1210(reading, to) || !Spells1210(reading, from)) return p;
        const std::vector<StatWord> wf = WordsOf1210(reading, from), wt = WordsOf1210(reading, to);
        if (wt.empty() && to.size() > from.size() && to.compare(0, from.size(), from) == 0) return p; // (東京 -> 東京都)
        size_t ra = 0, rz = reading.size(), sa = 0, sz = from.size(), ta = 0, tz = to.size(); // the part that differs: reading, from, to
        if (!wf.empty() && !wt.empty()) {
            // from one word boundary that both have to the next: the first and the last stretch that differ
            bool in = false;
            size_t f = 0, t = 0, fa = 0, ta0 = 0, at = 0; // words, where the stretch begins in the texts, in the reading
            size_t fe = 0, te = 0;
            while (f < wf.size() && t < wt.size()) {
                fe += wf[f].surface.size(); te += wt[t].surface.size();
                size_t ef = wf[f].end, et = wt[t].end;
                ++f; ++t;
                while (ef != et) {
                    if (ef < et) { if (f >= wf.size()) return p; fe += wf[f].surface.size(); ef = wf[f++].end; }
                    else { if (t >= wt.size()) return p; te += wt[t].surface.size(); et = wt[t++].end; }
                }
                if (from.compare(fa, fe - fa, to, ta0, te - ta0) != 0) {
                    if (!in) { ra = at; sa = fa; ta = ta0; in = true; }
                    rz = ef; sz = fe; tz = te;
                }
                fa = fe; ta0 = te; at = ef;
            }
            if (!in) return p;
            // words at the edges that both have, though one of them within a longer word (斉藤さん / 齋藤|さん, 濃いコーヒー / 濃い|珈琲)
            const auto trim = [&](const std::vector<StatWord>& w, const std::wstring& a, size_t& as, size_t& az, const std::wstring& b, size_t& bs, size_t& bz) {
                for (const auto& x : w) {
                    if (x.start != ra || x.end >= rz) continue;
                    const size_t n = x.surface.size();
                    if (n < az - as && n < bz - bs && a.compare(as, n, x.surface) == 0 && b.compare(bs, n, x.surface) == 0) { ra = x.end; as += n; bs += n; }
                }
                for (size_t k = w.size(); k-- > 0;) {
                    const auto& x = w[k];
                    if (x.end != rz || x.start <= ra) continue;
                    const size_t n = x.surface.size();
                    if (n < az - as && n < bz - bs && a.compare(az - n, n, x.surface) == 0 && b.compare(bz - n, n, x.surface) == 0) { rz = x.start; az -= n; bz -= n; }
                }
            };
            trim(wf, from, sa, sz, to, ta, tz);
            trim(wt, to, ta, tz, from, sa, sz);
        } else {
            size_t a = 0, z = 0; // the characters both have at the beginning and at the end
            while (a < from.size() && a < to.size() && from[a] == to[a]) ++a;
            while (z < from.size() - a && z < to.size() - a && from[from.size() - 1 - z] == to[to.size() - 1 - z]) ++z;
            const std::vector<StatWord>& w = wf.empty() ? wt : wf; // the words of the one the model can write
            const size_t len = wf.empty() ? to.size() : from.size(), end = len - z;
            bool in = false;
            size_t at = 0, xa = 0, xz = len;
            for (const auto& x : w) {
                const size_t e = at + x.surface.size();
                const bool hit = a < end ? at < end && e > a : e == a || (at < a && e > a) || (a == 0 && at == 0); // (something put in: it belongs to the word before)
                if (hit) { if (!in) { ra = x.start; xa = at; in = true; } rz = x.end; xz = e; }
                at = e;
            }
            if (w.empty()) { // Kana at both ends that all three share, as far as it is particles or さん
                size_t k = 0;
                while (k < z && k + 1 < reading.size() && reading[reading.size() - 1 - k] == from[from.size() - 1 - k] && IsHira(from[from.size() - 1 - k])) ++k;
                for (; k > 0; --k) {
                    const std::wstring_view t = std::wstring_view(from).substr(from.size() - k);
                    if (FunctionWords1210(t) || Honorific(t)) break;
                }
                rz = reading.size() - k; xz = len - k;
            } else if (!in) return p;
            sa = ta = xa; // (what lies before it is the same in both, and so is what follows)
            sz = from.size() - (len - xz); tz = to.size() - (len - xz);
            if (sz < sa || tz < ta) return p;
        }
        p.reading = reading.substr(ra, rz - ra);
        p.from = from.substr(sa, sz - sa);
        p.to = to.substr(ta, tz - ta);
        using D = MappedStatDict;
        uint8_t first = 255, last = 255, toFirst = 255, toLast = 255; // kinds of the words (of a part of a word: as its other end shows)
        bool proper = false, toProper = false;
        for (const auto& w : wf) if (w.start < rz && w.end > ra) {
            if (first == 255) first = _mappedStat.GroupOf(w.start < ra ? w.rid : w.lid);
            last = _mappedStat.GroupOf(w.end > rz || w.start >= ra ? w.lid : w.rid);
            proper |= Group1210(w) == D::G_PROPER;
        }
        for (const auto& w : wt) if (w.start < rz && w.end > ra) {
            if (toFirst == 255) toFirst = _mappedStat.GroupOf(w.start < ra ? w.rid : w.lid);
            toLast = _mappedStat.GroupOf(w.end > rz || w.start >= ra ? w.lid : w.rid);
            toProper |= Group1210(w) == D::G_PROPER;
        }
        p.group = first;
        while (p.reading.size() > 2 && p.from.size() > 1 && p.to.size() > 1) { // a title that is the same in both
            size_t n = 0;
            for (size_t k = 1; k < p.reading.size() && k < p.from.size() && k < p.to.size(); ++k) {
                const std::wstring_view t = std::wstring_view(p.from).substr(p.from.size() - k);
                if (AllHira(t) && Honorific(t) && std::wstring_view(p.to).substr(p.to.size() - k) == t && std::wstring_view(p.reading).substr(p.reading.size() - k) == t) n = k;
            }
            if (!n) break;
            p.reading.resize(p.reading.size() - n); p.from.resize(p.from.size() - n); p.to.resize(p.to.size() - n);
            p.name = true;
        }
        p.name |= proper || (toProper && HasKanji(p.to)) || Honorific(std::wstring_view(from).substr(sz));
        // A word of another kind (より / 和, ており / 下り, 服 / 拭く) was right in that sentence and says nothing about others.
        const auto noun = [](uint8_t g) { return g == D::G_NOUN || g == D::G_SAHEN || g == D::G_NA_ADJ || g == D::G_ADV_NOUN || g == D::G_PRONOUN; };
        const bool same = (!KanjiOf(p.from).empty() && KanjiOf(p.from) == KanjiOf(p.to)) || last == 255 || (toLast == 255 ? noun(last) : first == toFirst && last == toLast) ||
                          (noun(first) && noun(last) && noun(toFirst) && noun(toLast)) || (HasKanji(p.to) && Writes1210(p.reading, p.to, first)); // (not 見て -> みて: してみて)
        const auto fits = [&](const std::wstring& t) { return KanaFit(p.reading, t) || AllLatin(t); };
        if ((!p.name && !same) || p.reading.empty() || !fits(p.from) || !fits(p.to)) { p.from.clear(); return p; }
        const std::wstring word = p.reading;
        while (p.reading.size() > 1 && p.from.size() > 1 && p.to.size() > 1 && IsHira(p.reading.back()) && p.reading.back() == p.from.back() && p.from.back() == p.to.back()) {
            p.ending.insert(p.ending.begin(), p.reading.back());
            p.reading.pop_back(); p.from.pop_back(); p.to.pop_back();
        }
        const auto inflected = [](uint8_t g) { return g == D::G_VERB || g == D::G_VERB_DEP || g == D::G_ADJ || g == D::G_ADJ_DEP; };
        p.inflects = !p.ending.empty() && inflected(last) && (HasKanji(p.from) || p.from.size() >= 2);
        p.oneWord = !p.name && OneWord(p.from, p.to);
        if (p.oneWord && AllHira(p.from) && !HasKanji(p.to) && p.from.size() <= 2) p.oneWord = false; // ごみ -> ゴミ, but not かな|か -> カナか
        if (p.oneWord && AllHira(p.from) && HasKanji(p.to)) {
            // Kana that stand for more than one word of that kind (かけて: 掛けて, 駆けて, 書けて; もの: 物, 者) or for one that is mostly written in Kana (…たところ).
            bool several = word == L"ところ" || word == L"こと" || word == L"もの";
            uint32_t cnt = 0;
            const AddyStatToken* toks = _mappedStat.Lookup(word, cnt);
            int own = 1 << 20;
            for (uint32_t i = 0; toks && i < cnt; ++i) if (_mappedStat.Surface(toks[i]) == p.to + p.ending) own = std::min(own, (int)toks[i].cost);
            for (uint32_t i = 0; toks && i < cnt && !several; ++i) {
                const std::wstring s(_mappedStat.Surface(toks[i]));
                const uint8_t g = _mappedStat.GroupOf(toks[i].lid);
                several = (g == first || (noun(g) && noun(first))) && HasKanji(s) && !OneWord(s, p.to + p.ending) && toks[i].cost <= own + Tune(L"learnSeveral", 1500);
            }
            if (several) p.oneWord = false, p.strict = true;
        }
        if (!p.name && !p.oneWord && (inflected(first) || inflected(last))) p.strict = true;
        // 受け付け -> 受付: a noun only (not 受付ます; and あそび -> 遊 is no word at all)
        p.bare = !p.name && HasKanji(p.from) && IsHira((p.from + p.ending).back()) && IsKanji((p.to + p.ending).back());
        if (p.bare && !Writes1210(word, p.to, D::G_NOUN) && !Writes1210(word, p.to, D::G_SAHEN) && !Writes1210(word, p.to, D::G_ADV_NOUN) && !Writes1210(word, p.to, D::G_ADVERB)) p.from.clear();
        return p;
    }
    const std::vector<AddyLearn::Prefer>& Prefs1210() {
        if (!_prefsDirty) return _prefs;
        _prefsDirty = false;
        _prefs.clear();
        for (const auto& r : _learningStats) for (const auto& s : r.second) {
            if (s.second.instead.empty()) continue;
            const std::wstring key = r.first + L'\t' + s.first + L'\t' + s.second.instead;
            auto it = _preferOf.find(key);
            if (it == _preferOf.end()) it = _preferOf.emplace(key, MakePrefer1210(r.first, s.first, s.second.instead)).first;
            AddyLearn::Prefer p = it->second;
            p.ts = s.second.lastTs;
            if (!p.reading.empty() && !p.from.empty() && !p.to.empty() && p.from != p.to) _prefs.push_back(std::move(p));
        }
        // Chosen in both directions (暑い and later 熱い): the words around decide, not the habit. Of several choices the last one.
        std::vector<char> drop(_prefs.size(), 0);
        for (size_t i = 0; i < _prefs.size(); ++i) for (size_t j = 0; j < _prefs.size(); ++j) {
            const auto &x = _prefs[i], &y = _prefs[j];
            if (i == j || x.reading != y.reading || x.name != y.name) continue;
            if (x.from == y.to && x.to == y.from) drop[i] = 1;
            else if (x.from == y.from && x.ending == y.ending && (y.ts > x.ts || (y.ts == x.ts && j > i))) drop[i] = 1;
        }
        size_t n = 0;
        for (size_t i = 0; i < _prefs.size(); ++i) if (!drop[i]) { if (n != i) _prefs[n] = std::move(_prefs[i]); ++n; }
        _prefs.resize(n);
        return _prefs;
    }

    // The text of the sentence before and after clause `reading`.
    void Around1210(const std::wstring& reading, const std::wstring& prevContext, std::wstring& before, std::wstring& after) const {
        before = UseLeft();
        after.clear();
        size_t self = _clauseList.size();
        if (!_clauseHints.empty() && GetTickCount64() - _clauseHintsTick < 120000)
            for (size_t k = 0; k < _clauseList.size(); ++k) if (ThisClause134(k, reading)) { self = k; break; }
        if (self >= _clauseList.size() || _clauseList.size() < 2) { if (before.empty() && prevContext.size() <= 16) before = prevContext; return; }
        for (size_t k = 0; k < _clauseList.size(); ++k) {
            if (k == self) continue;
            const std::wstring* s = &_clauseList[k];
            if (const auto* h = HintAt134(k); h && !h->empty()) s = h;
            if (k + 1 == self && !prevContext.empty()) s = &prevContext;
            (k < self ? before : after) += *s;
        }
    }
    // How much more the words around speak for `x` than for `y`, compared with the two by themselves (cost units).
    double ContextFor1210(const std::wstring& before, const std::wstring& x, const std::wstring& y, const std::wstring& after, double* rarer = nullptr) const {
        if (!_mappedUse.IsOpen() || (before.empty() && after.empty())) return 0.0;
        const auto cost = [&](const std::wstring& t) { UseText u; u.Add(t); return UsageCost(u, true); };
        const double own = cost(y) - cost(x);
        if (rarer) *rarer = own;
        return (cost(before + y + after) - cost(before + x + after)) - own;
    }

    // v1.2.11: how much likelier (in nats) the ranker finds the sentence just converted with `x` in the place of its clause `reading` than
    // with `y`. false = it cannot tell: no sentence, or a text the model has no words for.
    struct RankSentence {
        std::wstring reading;
        std::vector<size_t> start;                                        // of each clause, and the end
        std::vector<std::vector<std::pair<std::wstring, UseText>>> words; // of each clause: the texts asked for so far
        StatLattice lat;
        bool ok = false;
    };
    mutable std::unique_ptr<RankSentence> _rankSentence;
    bool RankOdds1211(const std::wstring& reading, const std::wstring& prevContext, const std::wstring& x, const std::wstring& y, double& odds) const {
        const LeftKnown* left = LeftWords();
        if (!RankOn() || !LeftClear() || (_clauseList.size() + (left ? 1 : 0) < 2 && !(_rankSolo && _clauseList.size() == 1 && SoloOn(4))) || _clauseHints.empty() || GetTickCount64() - _clauseHintsTick >= 120000) return false;
        size_t self = 0;
        while (self < _clauseList.size() && !ThisClause134(self, reading)) ++self;
        if (self == _clauseList.size()) return false;
        std::wstring whole;
        std::vector<size_t> start{ 0 };
        for (const auto& c : _clauseList) { whole += c; start.push_back(whole.size()); }
        if (!_rankSentence || _rankSentence->reading != whole || _rankSentence->start != start) {
            _rankSentence = std::make_unique<RankSentence>();
            _rankSentence->reading = whole;
            _rankSentence->start = start;
            _rankSentence->words.resize(_clauseList.size());
            _rankSentence->ok = BuildStat(whole, _rankSentence->lat, false);
        }
        RankSentence& s = *_rankSentence;
        if (!s.ok) return false;
        const auto words = [&](size_t k, const std::wstring& text) {
            for (const auto& w : s.words[k]) if (w.first == text) return w.second;
            StatResult path;
            UseText u;
            if (s.lat.ConstrainedCost(start[k], start[k + 1], text, &path) < StatLattice::kInf) u = RegionText(whole, path.words, start[k], start[k + 1], text);
            else u.Add(text);
            s.words[k].emplace_back(text, u);
            return u;
        };
        StatResult px, py;
        const int cx = s.lat.ConstrainedCost(start[self], start[self + 1], x, &px), cy = s.lat.ConstrainedCost(start[self], start[self + 1], y, &py);
        if (cx >= StatLattice::kInf || cy >= StatLattice::kInf) return false;
        const UseText tx = RegionText(whole, px.words, start[self], start[self + 1], x), ty = RegionText(whole, py.words, start[self], start[self + 1], y);
        if (!tx.Known() || !ty.Known()) return false;
        UseText before, after;
        if (left) before = left->words;
        for (size_t k = 0; k < _clauseList.size(); ++k) {
            if (k == self) continue;
            const std::wstring* t = &_clauseList[k];
            if (const auto* h = HintAt134(k); h && !h->empty()) t = h;
            if (k + 1 == self && !prevContext.empty()) t = &prevContext;
            (k < self ? before : after).Add(words(k, *t));
        }
        odds = -((cx - cy) + RankGap(before, tx, ty, after) + RareCost(whole, px.words, py.words, start[self], start[self + 1]) * RankRare() +
                 SureGap131(whole, s.lat, px.words, py.words, start[self], start[self + 1], Tune(L"rule131", 100))) / RankTheta();
        return true;
    }

    // v1.2.10 (ADDY_TUNE list1210, bits; 0 = as v1.2.9): the candidate list. 1: until v1.2.9 it held the dictionary entries for the whole reading
    // and little else: いとうさんは offered 伊藤さんは, イトウサンハ and いとうさんは - nothing to choose 伊東 with; かいぎの offered 会議の合間 and
    // 会議の運営, but not 懐疑の. Now the first candidate (it stays) is followed by the other spellings of the same reading, the likely
    // ones first (the model's cost + the usage table after the clause before), then predictions, Katakana and Hiragana, then the rest.
    // 2: a prediction is never the first candidate (while ごかくにん is being typed, ごかくに showed ご確認よろしくお願いします).
    // The preview converts the whole text again at every key, so most clauses come again and again: what the model finds for a clause
    // is kept for the latest 64 of them (until the user dictionary changes).
    struct Spelling1210 { std::wstring text; int cost; };
    struct Spellings1210 { std::wstring reading; int best = 0; std::vector<Spelling1210> all; };
    const Spellings1210* SpellingsOf1210(const std::wstring& reading) {
        for (const auto& s : _spellings) if (s.reading == reading) return &s;
        StatResult best;
        StatLattice lat;
        if (!StatDecode(reading, best, lat, false)) return nullptr;
        std::vector<StatLattice::RankedPath> paths;
        lat.Ranked((size_t)Tune(L"listPaths", 40), Tune(L"listMargin", 9000), paths);
        if (_spellings.size() >= 64) _spellings.erase(_spellings.begin());
        _spellings.emplace_back();
        Spellings1210& s = _spellings.back();
        s.reading = reading;
        s.best = best.cost;
        for (auto& p : paths) s.all.push_back({ std::move(p.text), p.cost });
        return &s;
    }
    void FillList1210(const std::wstring& reading, const std::wstring& prevContext, std::vector<CandidateItem>& result) {
        const int bits = Tune(L"list1210", 3);
        if (!_mappedStat.IsOpen() || !(bits & 1) || result.empty() || reading.size() < 2 || reading.size() > 24) return;
        for (const wchar_t c : reading) if (!AddyLearn::IsHira(c)) return;
        const Spellings1210* const found = SpellingsOf1210(reading);
        if (!found) return;
        const auto& paths = found->all;
        if ((bits & 2) && !paths.empty() && result[0].annotation.compare(0, 2, L"予測") == 0 && !AddyLearn::KanaFit(reading, result[0].text)) {
            for (size_t i = 1; i < result.size(); ++i) if (result[i].text == paths[0].text) { result.erase(result.begin() + (std::ptrdiff_t)i); break; }
            result.insert(result.begin(), CandidateItem{ paths[0].text, L"", false, false, false, false });
        }
        // what the list holds so far: the user's own / other spellings / dates, marks, corrections / Katakana, Hiragana / predictions / longer words
        std::vector<CandidateItem> own, same, other, kana, more, longer;
        const std::wstring kata = RomajiConverter::HiraganaToKatakana(reading);
        for (size_t i = 1; i < result.size(); ++i) {
            CandidateItem& c = result[i];
            const bool fits = AddyLearn::KanaFit(reading, c.text);
            (c.isUserWord || (c.isLearned && c.annotation != L"事前学習") ? own
             : c.text == reading || c.text == kata ? kana
             : c.annotation.compare(0, 2, L"予測") == 0 ? more
             : !fits && !c.isAutoCorrected && HasKanjiChar(c.text) && !ContainsAnyDigit(c.text) ? longer
             : !fits ? other : same).push_back(std::move(c));
        }
        result.resize(1);
        const auto put = [&](CandidateItem&& c) {
            for (const auto& x : result) if (x.text == c.text) return false;
            result.push_back(std::move(c));
            return true;
        };
        // the other spellings by what they cost
        struct Item { double cost; const std::wstring* text; CandidateItem* item; };
        std::vector<Item> v;
        for (size_t k = 0; k < same.size(); ++k) {
            size_t j = 0;
            while (j < paths.size() && paths[j].text != same[k].text) ++j;
            v.push_back({ j < paths.size() ? (double)paths[j].cost : found->best + Tune(L"listOther", 6000) + 100.0 * k, &same[k].text, &same[k] }); // (the dictionary's own order)
        }
        for (const auto& p : paths) {
            bool had = p.text == reading || p.text == kata;
            for (const auto& c : same) had |= c.text == p.text;
            if (!had) v.push_back({ (double)p.cost, &p.text, nullptr });
        }
        // Also use the following clauses when ordering the *other* choices.
        // The first candidate and the user's own choices are kept out of v.
        const int listContext = _context134.IsOpen() ? Tune(L"ctxList134", 260) : 0;
        const bool lookAhead = _mappedUse.IsOpen() && Tune(L"rightList134", 1);
        std::wstring before, after;
        if ((lookAhead || listContext) && !v.empty() && (_clausePos134 != std::wstring::npos || !UseLeft().empty()))
            Around1210(reading, prevContext, before, after);
        const bool nested = (!before.empty() || !after.empty()) && before.size() + after.size() <= 96;
        const std::wstring main = nested && listContext ? before + result[0].text + after : L"";
        AddyContextModel::Sentence context(_context134, main, _contextWork134);
        double least = 1e18;
        for (auto& i : v) {
            if (_mappedUse.IsOpen()) {
                UseText u;
                if (nested && lookAhead) u.Add(before);
                else if (prevContext.size() <= 16) u.Add(prevContext);
                u.Add(*i.text);
                if (nested && lookAhead) u.Add(after);
                i.cost += UsageCost(u) * Tune(L"listUse", 100) / 100.0;
            }
            if (main.size() >= 4 && main.size() <= 96 && *i.text != result[0].text) {
                bool kanji = false;
                const float delta = context.Difference(before + *i.text + after, 1, &kanji, .23f, Tune(L"ctxGuard134", 3));
                if (kanji && delta != 0.f) i.cost -= listContext * std::clamp(delta + 1.5f, -3.f, 8.f);
            }
            least = std::min(least, i.cost);
        }
        std::stable_sort(v.begin(), v.end(), [](const Item& a, const Item& b) { return a.cost < b.cost; });
        const auto take = [&](const Item& i) { return put(i.item ? CandidateItem(*i.item) : CandidateItem{ *i.text, L"", false, false, false, false }); };
        // Within a sentence nothing longer can follow (会議の|資料を: not 会議の合間).
        bool last = true;
        if (!_clauseHints.empty() && GetTickCount64() - _clauseHintsTick < 120000)
            for (size_t k = 0; k < _clauseList.size(); ++k) if (ThisClause134(k, reading)) { last = k + 1 == _clauseList.size(); break; }
        for (auto& c : own) put(std::move(c));
        const size_t first = (size_t)Tune(L"listFirst", 6), close = (size_t)Tune(L"listNear", 5000);
        size_t n = 0, k = 0;
        bool marked = false;
        const auto marks = [&] { // up to three dates, numerals or corrections, but one emoji
            if (marked) return;
            marked = true;
            size_t some = 0, emoji = 0;
            for (const auto& c : other) {
                const bool mark = !c.isAutoCorrected && !ContainsAnyDigit(c.text) && !HasKanjiChar(c.text) && c.text[0] >= 0x2000 && !(c.text[0] >= 0x3041 && c.text[0] <= 0x30FF);
                if (some < 3 && n < first && !(mark && emoji)) { some += put(CandidateItem(c)); emoji += mark; }
            }
            n += some;
        };
        const bool number = std::any_of(result[0].text.begin(), result[0].text.end(), [](wchar_t c) { return (c >= L'0' && c <= L'9') || std::wstring_view(L"一二三四五六七八九十百千万").find(c) != std::wstring_view::npos; });
        if (number) marks(); // 二時間: 2時間
        for (; k < v.size() && n < first && v[k].cost <= least + close; ++k) {
            if (n == 2) marks();
            n += take(v[k]);
        }
        marks();
        if (last) for (size_t m = 0; m < more.size() && m < 2; ++m) n += put(CandidateItem(more[m]));
        for (; k < v.size() && n < first; ++k) n += take(v[k]);
        for (auto& c : kana) put(std::move(c));
        for (size_t m = k; m < v.size(); ++m) if (v[m].item) take(v[m]);
        for (auto& c : other) put(std::move(c));
        for (; k < v.size() && result.size() < (size_t)Tune(L"listAll", 27); ++k) take(v[k]);
        for (auto& c : more) put(std::move(c));
        for (auto& c : longer) put(std::move(c));
    }

    void ApplyLearned1210(const std::wstring& reading, const std::wstring& prevContext, std::vector<CandidateItem>& result) {
        using namespace AddyLearn;
        if (!Learn1210(1) || result.empty() || result[0].isUserWord || result[0].isAutoEnglish || (_learningStats.empty() && _bigramChosen.empty())) return;
        for (const wchar_t c : reading) if (!IsHira(c)) return;
        const auto take = [&](const std::wstring& t, const wchar_t* why, size_t place) {
            size_t k = 0;
            while (k < result.size() && result[k].text != t) ++k;
            if (k <= place && k < result.size()) return;
            CandidateItem it{ t, why, false, false, false, true };
            if (k < result.size()) { it = std::move(result[k]); it.isLearned = true; it.annotation = why; result.erase(result.begin() + (std::ptrdiff_t)k); }
            result.insert(result.begin() + (std::ptrdiff_t)std::min(place, result.size()), std::move(it));
        };
        // The same clause after the same clause: what was chosen there.
        const auto b = _bigramChosen.find(prevContext);
        if (!prevContext.empty() && b != _bigramChosen.end()) {
            const auto r = b->second.find(reading);
            if (r != b->second.end()) { take(r->second, L"連想学習", 0); return; }
        }
        const bool sentence = !_clauseHints.empty() && _clauseList.size() >= 2 && GetTickCount64() - _clauseHintsTick < 120000 &&
                              std::find(_clauseList.begin(), _clauseList.end(), reading) != _clauseList.end();
        std::wstring before, after;
        bool around = false;
        const auto against = [&](const std::wstring& other) { // the words around speak for what stands there
            if (!Learn1210(2)) return false;
            if (!around) { Around1210(reading, prevContext, before, after); around = true; }
            return ContextFor1210(before, result[0].text, other, after) > Tune(L"learnCtx", 800);
        };
        const std::wstring top = result[0].text;
        const LearningStat* best = nullptr;
        const std::wstring* chosen = nullptr;
        const auto own = _learningStats.find(reading);
        if (own != _learningStats.end())
            for (const auto& s : own->second) if (!s.second.instead.empty() && (!best || s.second.lastTs > best->lastTs)) { best = &s.second; chosen = &s.first; }
        if (!sentence && Learn1210(4) && chosen) {
            if (*chosen != top && !against(*chosen)) { take(*chosen, L"学習", 0); return; }
        }
        {
            const bool number = _numClauses.count(reading) != 0; // its numerals stay (but: 六か月 -> 六ヶ月)
            std::vector<const Prefer*> maybe;
            for (const auto& p : Prefs1210()) if ((!number || (p.oneWord && Counter(p.from) && Counter(p.to))) && reading.find(p.reading) != std::wstring::npos && (p.name || top.find(p.from) != std::wstring::npos)) maybe.push_back(&p);
            if (!maybe.empty()) {
                std::vector<StatWord> words = WordsOf1210(reading, top);
                const bool known = !words.empty();
                if (!known) { StatWord w; w.end = reading.size(); w.surface = top; words.push_back(w); }
                const Prefer* hit = nullptr;
                std::wstring text, aside; // (aside: what does not fit here)
                size_t at = 0;
                bool ask = false; // the words around have a say
                const auto offer = [&](const Prefer* p, std::wstring&& t, bool fits, bool check) {
                    if (t == top) return;
                    if (!fits) { if (aside.empty()) aside = std::move(t); return; }
                    if (hit && hit->reading.size() + hit->ending.size() >= p->reading.size() + p->ending.size()) return;
                    hit = p;
                    ask = check;
                    text = std::move(t);
                };
                for (size_t i = 0; i < words.size(); at += words[i].surface.size(), ++i) {
                    size_t len = 0;
                    for (size_t j = i; j < words.size() && j < i + 4; ++j) {
                        len += words[j].surface.size();
                        const std::wstring_view r = std::wstring_view(reading).substr(words[i].start, words[j].end - words[i].start), s = std::wstring_view(top).substr(at, len);
                        const std::wstring_view next = std::wstring_view(top).substr(at + len);
                        const uint8_t g0 = Group1210(words[i]), g1 = Group1210(words[j]);
                        for (const Prefer* p : maybe) {
                            if (r.size() < p->reading.size() || r.substr(0, p->reading.size()) != p->reading) continue;
                            const std::wstring_view x = r.substr(p->reading.size()); // what follows the word
                            if (s.size() <= x.size() || s.substr(s.size() - x.size()) != x || (!x.empty() && !AllHira(x))) continue;
                            const std::wstring_view now = s.substr(0, s.size() - x.size());
                            if (p->name) {
                                // a person's name: another one of the same reading gives way too (斉藤 -> 齋藤, chosen once, for 斎藤 as well);
                                // a common word before さん (皆さん, 患者さん) as far as the words around allow it
                                if (now == p->to || (!x.empty() && !Honorific(x))) continue;
                                const bool person = g0 == MappedStatDict::G_PROPER && words[i].lid >= MappedStatDict::kIdPerson && words[i].lid <= MappedStatDict::kIdPersonLast;
                                if (!around) { Around1210(reading, prevContext, before, after); around = true; }
                                const bool title = !x.empty() || Honorific(next) || (next.empty() && Honorific(after)), sure = person || (g0 == MappedStatDict::G_PROPER && now == p->from);
                                if (now == p->from || sure || title) offer(p, top.substr(0, at) + p->to + std::wstring(x) + std::wstring(next), sure || title, !sure);
                                continue;
                            }
                            if (now != p->from) continue;
                            if (p->bare && g1 == MappedStatDict::G_VERB && !next.empty() && std::wstring_view(L"はがをにのでもとへや").find(next[0]) == std::wstring_view::npos) continue;
                            const bool more = p->oneWord && p->reading.size() + p->ending.size() >= 4 && x.substr(0, p->ending.size()) == p->ending; // ありがとう|ございました
                            if (x != p->ending && !more && !(p->inflects && i == j && Writes1210(r, p->to + std::wstring(x), g1))) continue;
                            if (p->group != 255 && known && g0 != p->group && !(p->oneWord && i == j && (p->group == MappedStatDict::G_VERB_DEP && g0 == MappedStatDict::G_VERB ? Writes1210(r, p->to + std::wstring(x), g0) : Writes1210(r, p->to + std::wstring(x), g0, now, x)))) continue;
                            offer(p, top.substr(0, at) + p->to + std::wstring(x) + std::wstring(next), true, !p->oneWord);
                        }
                        if (i == j) for (const Prefer* p : maybe) { // within a longer word: 昔の友達, 赤いバラ, ご存じの方
                            if (!p->oneWord || p->from.size() < 2 || r.size() <= p->reading.size() || (!HasKanji(p->from) && !IsKata(p->from[0]) && p->from.size() < 4)) continue;
                            const std::wstring pr = p->reading + p->ending, ps = p->from + p->ending;
                            const size_t o = r.find(pr), q = s.find(ps);
                            if (o == std::wstring_view::npos || q == std::wstring_view::npos || (o == 0) != (q == 0)) continue;
                            const std::wstring_view r2 = r.substr(o + pr.size()), s2 = s.substr(q + ps.size());
                            if ((o && !KanaFit(r.substr(0, o), s.substr(0, q)) && !(number && NoKana(s.substr(0, q)))) || r2.empty() != s2.empty() || (!r2.empty() && !KanaFit(r2, s2))) continue;
                            offer(p, top.substr(0, at + q) + p->to + top.substr(at + q + p->from.size()), true, false);
                        }
                    }
                }
                if (hit) {
                    double ctx = 0.0, rare = 0.0; // what the words around say; how much rarer the word is
                    if (ask) {
                        if (!around) { Around1210(reading, prevContext, before, after); around = true; }
                        ctx = ContextFor1210(before, top, text, after, &rare);
                    }
                    if (!ask || !Learn1210(2) || (hit->strict ? std::max(ctx, ctx + rare) <= -Tune(L"learnFor", 300) : ctx + rare <= Tune(L"learnCtx", 800))) { take(text, L"学習", 0); return; }
                    aside = std::move(text);
                }
                if (Learn1210(8) && !aside.empty()) { take(aside, L"学習", 1); return; }
            }
        }
        if (!Learn1210(8)) return;
        if (chosen && *chosen != top) { take(*chosen, L"学習", 1); return; }
        const auto old = _learningDict.find(reading);
        if (!chosen && old != _learningDict.end() && !old->second.empty() && old->second.back() != top) take(old->second.back(), L"学習", 1);
    }

    // v1.3.4. A sentence can contain the same Kana clause more than once
    // (銀行の口座を ... 英語の講座を). Keep the occurrence selected by the caller.
    // A recut or a single-word lookup may have no corresponding index.
    bool ThisClause134(size_t k, const std::wstring& reading) const {
        return _clauseList[k] == reading && (_clausePos134 == std::wstring::npos || k == _clausePos134);
    }

    const std::wstring* HintAt134(size_t k, bool digits = false) const {
        if (k >= _clauseList.size()) return nullptr;
        const auto& hints = digits ? _digitHints : _clauseHints;
        const auto& r = _clauseList[k];
        if (hints.size() == _clauseList.size() && hints[k].first == r) return &hints[k].second;
        // The MS-IME and numeric lists can omit entries. With fewer hints
        // for this reading than occurrences, don't borrow another one's text.
        size_t nth = 0, count = 0;
        for (size_t i = 0; i < _clauseList.size(); ++i) if (_clauseList[i] == r) {
            if (i < k) ++nth;
            ++count;
        }
        size_t seen = 0;
        const std::wstring* result = nullptr;
        for (const auto& h : hints) if (h.first == r && seen++ == nth) result = &h.second;
        return seen == count ? result : nullptr;
    }

    const std::wstring* CurrentHint134(const std::wstring& reading, bool digits = false) const {
        if (_clausePos134 < _clauseList.size() && _clauseList[_clausePos134] == reading)
            return HintAt134(_clausePos134, digits);
        for (const auto& h : digits ? _digitHints : _clauseHints) if (h.first == reading) return &h.second;
        return nullptr;
    }

    std::vector<CandidateItem> Convert(
        const std::wstring& reading,
        const std::wstring& rawAscii,
        bool useMsImeFallback,
        bool autoEnglishMix,
        int maxCandidates,
        bool autoCorrectTypo = true,
        bool enableLearning = true,
        bool enablePrediction = true,
        bool enableDynamicConvert = true,
        const std::wstring& prevContext = L"",
        size_t position = std::wstring::npos) {

        struct ClauseScope {
            size_t& current;
            size_t saved;
            ~ClauseScope() { current = saved; }
        } restore{_clausePos134, _clausePos134};
        _clausePos134 = position < _clauseList.size() && _clauseList[position] == reading &&
                        _mappedStat.IsOpen() && Tune(L"slot134", 1) ? position : std::wstring::npos;

        AddyTrending::gEveryday1210 = CuratedOn(1);
        ReloadUserDictIfChanged();
        if (enableLearning) ReloadLearningIfChanged();
        ReloadCandPrefsIfChanged();
        std::vector<CandidateItem> result;
        result.reserve(16);

        // Zero-allocation dedup (result has <=27 items, L1 linear scan beats unordered_set heap allocs!)
        auto addCand = [&](const std::wstring& text, const std::wstring& ann, bool isUser,
                           bool isAutoEn = false, bool isTypoFix = false, bool isLearn = false) {
            if (text.empty()) return;
            for (const auto& existing : result) {
                if (existing.text == text) return;
            }
            result.push_back({ text, ann, isUser, isAutoEn, isTypoFix, isLearn });
        };

        // 1. User Dictionary (ALWAYS HIGHEST PRIORITY! Ranked by actual usage frequency, then newest!)
        if (!rawAscii.empty()) {
            auto kit = _userKeyDict.find(ToLower(rawAscii));
            if (kit != _userKeyDict.end()) {
                for (auto rit = kit->second.rbegin(); rit != kit->second.rend(); ++rit) {
                    addCand(rit->text, rit->annotation, true, false, false, false);
                }
            }
        }
        auto checkUser = [&](const std::wstring& key) {
            if (key.empty()) return;
            auto uit = _userDict.find(key);
            if (uit != _userDict.end()) {
                std::vector<const CandidateItem*> ordered;
                ordered.reserve(uit->second.size());
                for (auto rit = uit->second.rbegin(); rit != uit->second.rend(); ++rit) {
                    ordered.push_back(&(*rit));
                }
                if (enableLearning && ordered.size() > 1 && Learn1210(1)) { // v1.2.10: the one taken from the list last comes first
                    auto sit = _learningStats.find(key);
                    const auto when = [&](const CandidateItem* a) {
                        const auto i = sit->second.find(a->text);
                        return i == sit->second.end() || (i->second.instead.empty() && i->second.count < 2) ? (int64_t)0 : i->second.lastTs;
                    };
                    if (sit != _learningStats.end()) std::stable_sort(ordered.begin(), ordered.end(), [&](const CandidateItem* a, const CandidateItem* b) { return when(a) > when(b); });
                } else if (enableLearning && ordered.size() > 1) {
                    auto sit = _learningStats.find(key);
                    if (sit != _learningStats.end()) {
                        const auto& smap = sit->second;
                        std::stable_sort(ordered.begin(), ordered.end(), [&](const CandidateItem* a, const CandidateItem* b) {
                            int ca = 0, cb = 0;
                            auto ia = smap.find(a->text); if (ia != smap.end()) ca = ia->second.count;
                            auto ib = smap.find(b->text); if (ib != smap.end()) cb = ib->second.count;
                            return ca > cb;
                        });
                    }
                }
                for (const CandidateItem* item : ordered) {
                    addCand(item->text, item->annotation, true, false, false, false);
                }
            }
        };
        checkUser(reading);
        if (rawAscii != reading) checkUser(rawAscii);

        // 1.02. Prefix User Dictionary match inside clauses/sentences (e.g. "あでぃを" -> "Addy IMEを", "あでぃです" -> "Addy IMEです")
        if (reading.size() >= 2 && !_userDict.empty()) {
            size_t maxP = std::min((size_t)16, reading.size() - 1);
            for (size_t plen = maxP; plen >= 1; --plen) {
                std::wstring pref = reading.substr(0, plen);
                auto uit = _userDict.find(pref);
                if (uit != _userDict.end() && !uit->second.empty()) {
                    std::wstring rem = reading.substr(plen);
                    std::wstring remConv = ConvertJpSpanSmart(rem, useMsImeFallback);
                    for (auto rit = uit->second.rbegin(); rit != uit->second.rend(); ++rit) {
                        addCand(rit->text + remConv, rit->annotation, true, false, false, false);
                    }
                    break;
                }
            }
        }
        if (rawAscii.size() >= 2 && !_userKeyDict.empty()) {
            std::wstring lowerRaw = ToLower(rawAscii);
            size_t maxK = std::min((size_t)16, lowerRaw.size() - 1);
            for (size_t klen = maxK; klen >= 2; --klen) {
                auto kit = _userKeyDict.find(lowerRaw.substr(0, klen));
                if (kit != _userKeyDict.end() && !kit->second.empty()) {
                    std::wstring remAscii = rawAscii.substr(klen);
                    std::wstring remKana;
                    if (_romajiHelper.ConvertsCleanlyToKana(remAscii, remKana) && !remKana.empty()) {
                        std::wstring remConv = ConvertJpSpanSmart(remKana, useMsImeFallback);
                        for (auto rit = kit->second.rbegin(); rit != kit->second.rend(); ++rit) {
                            addCand(rit->text + remConv, rit->annotation, true, false, false, false);
                        }
                        break;
                    }
                }
            }
        }

        // 1.05. Scientific Math / Radix / Unit Evaluation (e.g. "sqrt(144)="->"12", "0xFF="->"255", "10inch="->"25.4cm")
        std::wstring mathResult;
        std::wstring unitLabel;
        bool isUnitOrRadix = TryEvaluateUnitOrRadix(rawAscii, mathResult, unitLabel);
        bool isMathExpr = isUnitOrRadix || TryEvaluateMathExpr(rawAscii, mathResult);
        if (isMathExpr) {
            addCand(mathResult, isUnitOrRadix ? unitLabel : L"計算結果", false, false, false, false);
            bool allIntDig = (mathResult.size() >= 4);
            for (wchar_t c : mathResult) if (c < L'0' || c > L'9') { allIntDig = false; break; }
            if (allIntDig) {
                addCand(FormatWithCommas(mathResult), L"桁区切り", false, false, false, false);
            }
            addCand(rawAscii + mathResult, L"式＋結果", false, false, false, false);
            addCand(rawAscii, L"数式", false, false, false, false);
        }

        // 1.1. Flexible punctuation toggle & frequent repeated-symbol shortcuts (。。。->..., ーー->――, ！！->!!, ｗｗ->ww, etc.)
        if (reading == L"。" || reading == L".") {
            addCand(reading, L"句点", false, false, false, false);
            addCand(reading == L"。" ? L"." : L"。", L"切替", false, false, false, false);
            addCand(L"．", L"全角", false, false, false, false);
        } else if (reading == L"、" || reading == L",") {
            addCand(reading, L"読点", false, false, false, false);
            addCand(reading == L"、" ? L"," : L"、", L"切替", false, false, false, false);
            addCand(L"，", L"全角", false, false, false, false);
        } else if (reading == L"。。。" || reading == L"..." || rawAscii == L"...") {
            addCand(L"...", L"三点", false, false, false, false);
            addCand(L"…", L"三点リーダ", false, false, false, false);
            addCand(L"・・・", L"記号", false, false, false, false);
            addCand(L"。。。", L"そのまま", false, false, false, false);
        } else if (reading == L"。。" || reading == L".." || rawAscii == L"..") {
            addCand(L"..", L"記号", false, false, false, false);
            addCand(L"‥", L"二点リーダ", false, false, false, false);
            addCand(L"…", L"三点リーダ", false, false, false, false);
            addCand(L"。。", L"そのまま", false, false, false, false);
        } else if (reading == L"・・・" || reading == L"・・") {
            addCand(L"…", L"三点リーダ", false, false, false, false);
            addCand(L"...", L"三点", false, false, false, false);
            addCand(reading, L"記号", false, false, false, false);
        } else if (reading == L"ーー" || rawAscii == L"--") {
            addCand(L"――", L"ダッシュ", false, false, false, false);
            addCand(L"--", L"半角", false, false, false, false);
            addCand(L"──", L"罫線", false, false, false, false);
            addCand(L"ーー", L"そのまま", false, false, false, false);
        } else if (reading == L"ーーー" || rawAscii == L"---") {
            addCand(L"───", L"罫線", false, false, false, false);
            addCand(L"---", L"半角", false, false, false, false);
            addCand(L"———", L"ダッシュ", false, false, false, false);
            addCand(L"ーーー", L"そのまま", false, false, false, false);
        } else if (reading == L"！！" || rawAscii == L"!!") {
            addCand(L"!!", L"半角", false, false, false, false);
            addCand(L"！！", L"全角", false, false, false, false);
            addCand(L"‼", L"記号", false, false, false, false);
        } else if (reading == L"！？" || rawAscii == L"!?") {
            addCand(L"!?", L"半角", false, false, false, false);
            addCand(L"！？", L"全角", false, false, false, false);
            addCand(L"⁉", L"記号", false, false, false, false);
        } else if (reading == L"？？" || rawAscii == L"??") {
            addCand(L"??", L"半角", false, false, false, false);
            addCand(L"？？", L"全角", false, false, false, false);
            addCand(L"⁇", L"記号", false, false, false, false);
        } else if (reading == L"「」" || rawAscii == L"[]") {
            addCand(L"「」", L"括弧", false, false, false, false);
            addCand(L"『』", L"二重括弧", false, false, false, false);
            addCand(L"【】", L"隅付き", false, false, false, false);
            addCand(L"[]", L"半角", false, false, false, false);
        } else if (rawAscii == L"ww" || reading == L"ｗｗ") {
            addCand(L"ww", L"ネット", false, false, false, false);
            addCand(L"笑", L"漢字", false, false, false, false);
            addCand(L"ｗｗ", L"全角", false, false, false, false);
        } else if (rawAscii == L"www" || reading == L"ｗｗｗ") {
            addCand(L"www", L"ネット", false, false, false, false);
            addCand(L"草", L"ネット", false, false, false, false);
            addCand(L"笑", L"漢字", false, false, false, false);
        } else if (reading == L"てんてん") {
            addCand(L"…", L"三点リーダ", false, false, false, false);
            addCand(L"...", L"三点", false, false, false, false);
            addCand(L"・・・", L"記号", false, false, false, false);
        } else if (reading == L"やじるし") {
            addCand(L"→", L"記号", false, false, false, false);
            addCand(L"←", L"記号", false, false, false, false);
            addCand(L"↑", L"記号", false, false, false, false);
            addCand(L"↓", L"記号", false, false, false, false);
            addCand(L"⇒", L"記号", false, false, false, false);
        } else if (reading == L"かっこ") {
            addCand(L"（）", L"括弧", false, false, false, false);
            addCand(L"()", L"半角", false, false, false, false);
            addCand(L"「」", L"鉤括弧", false, false, false, false);
            addCand(L"【】", L"隅付き", false, false, false, false);
        }

        // 1.2. Learned Conversion History (adapts to user's personal choices!)
        if (enableLearning && !reading.empty() && !Learn1210(1)) {
            auto lit = _learningDict.find(reading);
            if (lit != _learningDict.end()) {
                for (auto rit = lit->second.rbegin(); rit != lit->second.rend(); ++rit) {
                    addCand(*rit, L"学習", false, false, false, true);
                }
            }
        }

        // 1.5. Single Japanese particle, typed symbols, or already-converted Kanji/Katakana stays intact as #1!
        static const wchar_t kParticles[] = L"はがをにでとのもへやて";
        if (reading.size() == 1 && wcschr(kParticles, reading[0]) != nullptr) {
            addCand(reading, L"助詞", false, false, false, false);
        } else if (!reading.empty() && IsSymbolOnly(reading)) {
            addCand(reading, L"記号", false, false, false, false);
        } else if (!reading.empty() && IsPureKatakanaWord(reading)) {
            addCand(reading, L"カタカナ", false, false, false, false);
        } else if (IsNaturalHiraganaWord(reading)) {
            addCand(reading, L"ひらがな", false, false, false, false);
        } else if (!reading.empty() && HasKanjiChar(reading)) {
            bool hasHira = false;
            for (wchar_t c : reading) {
                if (c >= 0x3041 && c <= 0x3096) { hasHira = true; break; }
            }
            if (!hasHira) {
                addCand(reading, L"そのまま", false, false, false, false);
            }
        }

        // 2. Meltype x ATOK Joint JP+EN Mixed Sentence Lattice Conversion
        bool addedMixed = false;
        if (autoEnglishMix && !rawAscii.empty()) {
            std::wstring mixedCanon, mixedExact;
            if (TryMixedSentenceConvert(rawAscii, useMsImeFallback, mixedCanon, mixedExact, enableLearning)) {
                if (Mixed1210(1)) for (const auto& m : { std::pair<wchar_t, wchar_t>{L'、', L','}, {L'。', L'.'} }) // the marks as the settings write them
                    if (reading.find(m.first) == std::wstring::npos && reading.find(m.second) != std::wstring::npos)
                        for (std::wstring* t : { &mixedCanon, &mixedExact }) std::replace(t->begin(), t->end(), m.first, m.second);
                addCand(mixedCanon, L"日英混合", false, true, false, false);
                if (!mixedExact.empty() && mixedExact != mixedCanon) {
                    addCand(mixedExact, L"日英 (入力まま)", false, true, false, false);
                }
                addedMixed = true;
            }
        }

        // 2.02. Mixed Half-Width Digit + Japanese Conversion (e.g. "1がつ"->"1月", "2026ねん"->"2026年", "きょうは3じ"->"今日は3時")
        bool addedDigitJp = false;
        if (!isMathExpr && !addedMixed && !reading.empty()) {
            std::wstring digitJpText;
            if (TryConvertMixedDigitJapanese(reading, useMsImeFallback, digitJpText)) {
                addCand(digitJpText, L"数字＋漢字", false, false, false, false);
                addedDigitJp = true;
            }
        }

        // 2.05. Pure ASCII version / numeric-alphanumeric tokens (e.g. v1.0.2, 0.9.1, 3.14, 192.168.1.1)
        // ALWAYS keep exact half-width ASCII as #1 candidate (skip when reading has Hiragana like "1がつ" or math expr!)
        bool readingHasKana = false;
        for (wchar_t c : reading) {
            if (c >= 0x3041 && c <= 0x3096) { readingHasKana = true; break; }
        }
        if (!isMathExpr && !addedMixed && !addedDigitJp && !readingHasKana && !rawAscii.empty()) {
            bool hasDigit = false;
            bool allSafeAscii = true;
            for (wchar_t c : rawAscii) {
                if (c >= L'0' && c <= L'9') {
                    hasDigit = true;
                } else if (!((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') ||
                             c == L'.' || c == L',' || c == L'-' || c == L'_' || c == L'/' || c == L':')) {
                    allSafeAscii = false;
                    break;
                }
            }
            if (hasDigit && allSafeAscii) {
                addCand(rawAscii, L"半角英数", false, true, false, false);
            }
        }

        // 3. Standalone Auto English Detection
        bool isEn = autoEnglishMix && !addedMixed && IsLikelyEnglish(rawAscii);
        if (isEn) {
            addCand(rawAscii, L"英語 (自動)", false, true, false, false);
        }

        // 3.5. Early Typo Auto-Correct when romaji had garbled leftover ASCII (e.g. nhiongo, argiatou, yoroskiu)!
        bool hasLeftoverAscii = false;
        for (wchar_t c : reading) {
            if ((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z')) { hasLeftoverAscii = true; break; }
        }
        if (autoCorrectTypo && !isEn && !addedMixed && hasLeftoverAscii && rawAscii.size() >= 3) {
            AddTypoCorrections(reading, rawAscii, addCand, 3);
        }

        // 3.8. Disambiguate [stem + particle] clauses (e.g. きょうは->今日は before 教派, わたしは->私は before わたしは)
        bool hasParticleEnd = (reading.size() >= 3 && !isEn && !addedMixed && !hasLeftoverAscii &&
                               wcschr(L"はがをにでとのもへ", reading.back()) != nullptr);
        std::wstring viterbiSentence;
        bool viterbiRan = false;
        bool viterbiHasUserOrLearn = false;
        bool viterbiPrefersHiragana = false;
        // v1.2.0-pre.13: the plain whole-reading Viterbi lattice (no N-best penalties) is identical for 3.8 / 4.05 / 4.2,
        // so decode it at most ONCE per Convert() call instead of up to 3 times.
        bool plainVitDone = false, plainVitOk = false;
        std::vector<ViterbiNode> plainVitPath;
        auto plainViterbi = [&]() -> const std::vector<ViterbiNode>* {
            if (!plainVitDone) {
                plainVitDone = true;
                plainVitOk = ViterbiDecode(reading, plainVitPath, false, enableLearning);
            }
            return plainVitOk ? &plainVitPath : nullptr;
        };
        if (hasParticleEnd) {
            const auto* pv = plainViterbi();
            if (pv && pv->size() >= 2) {
                const auto& vpath = *pv;
                viterbiRan = true;
                for (const auto& nd : vpath) {
                    if (nd.kind == 1) viterbiHasUserOrLearn = true;
                    viterbiSentence += nd.surface;
                }
                if (viterbiSentence == reading) {
                    viterbiPrefersHiragana = true;
                } else if (!viterbiSentence.empty() && viterbiSentence.back() == reading.back()) {
                    addCand(viterbiSentence, viterbiHasUserOrLearn ? L"文脈変換" : L"文節", viterbiHasUserOrLearn, false, false, false);
                }
            }
        }

        // 4. Zero-Copy Memory-Mapped Binary System Dictionary (addy_dict.bin)
        int effectiveMax = std::max(maxCandidates * 9, 81); // Support 27+ candidates (up to 9 pages x 9 = 81 candidates!)
        const AddyTrending::TrendingEntry* ambigTrending = nullptr;
        bool exactTrending = false;
        if (!isEn && !addedMixed && !reading.empty()) {
            if (const auto* te = AddyTrending::Find(reading)) {
                if (!te->ambiguous) {
                    exactTrending = true;
                    addCand(te->primary, L"流行・ネット", false, false, false, false);
                    if (te->secondary && te->secondary[0] != L'\0') {
                        addCand(te->secondary, L"流行・ネット", false, false, false, false);
                    }
                } else {
                    // Ambiguous short abbr / multi-meaning word: keep general word #1, insert slang at #2/#3!
                    ambigTrending = te;
                }
            }
        }
        // 4.00. Personal Bigram Sequence Learning (prevContext + reading -> learned surface!)
        if (enableLearning && !prevContext.empty() && !isEn && !addedMixed && !reading.empty() && !Learn1210(1)) {
            auto bit = _bigramLearn.find(prevContext);
            if (bit != _bigramLearn.end()) {
                auto rit = bit->second.find(reading);
                if (rit != bit->second.end() && !rit->second.empty()) {
                    addCand(rit->second, L"連想学習", false, false, false, true);
                }
            }
        }
        // 4.01. Preceding-Context Homophone Disambiguation & Pre-Trained Statistical Bigram LM (addy_lm.bin)
        if (!prevContext.empty() && !isEn && !addedMixed && !reading.empty()) {
            std::wstring ctxSurf;
            if (LookupContextualHomophone(prevContext, reading, ctxSurf)) {
                addCand(ctxSurf, L"文脈", false, false, false, false);
            } else if (_mappedLm.IsOpen()) {
                int biBonus = 0;
                std::wstring lmKey;
                if (_mappedLm.LookupBigram(prevContext, reading, ctxSurf, biBonus, lmKey)) {
                    addCand(ctxSurf, L"事前学習", false, false, false, true);
                }
            }
        }
        // 4.015. Core Pre-Trained Everyday Unigram LM (blocks forced ateji & forced Katakana on standalone words!)
        bool isCoreLmWord = false;
        if (!isEn && !addedMixed && _mappedLm.IsOpen() && !reading.empty()) {
            std::wstring lmSurf;
            int lmBias = 0, lmPos = 2;
            if (_mappedLm.LookupUnigram(reading, lmSurf, lmBias, lmPos) && lmBias <= -200) {
                addCand(lmSurf, L"", false, false, false, false);
                isCoreLmWord = true;
            }
        }
        // 4.02. Zero-Copy Memory-Mapped YouTuber / VTuber / Net Slang (addy_net.bin) & Practical Domain (addy_extra.bin)
        std::vector<MappedCandEntry> deferredNetCands;
        bool exactNetHit = false;
        std::wstring freqOverrideCheck;
        bool isEverydayOverride = (!isEn && !addedMixed && LookupFrequentTopOverride(reading, freqOverrideCheck));
        if (!isEn && !addedMixed && _mappedNet.IsOpen() && !reading.empty()) {
            std::vector<MappedCandEntry> netCands;
            if (GetDictionary().Network().Lookup(reading, netCands, 6) && !netCands.empty()) {
                if (reading.size() >= 3 && !ambigTrending && !isEverydayOverride && !isCoreLmWord && !IsNaturalHiraganaWord(reading) &&
                    !AddyTrending::EverydayNet1210(reading)) {
                    exactNetHit = true;
                    for (const auto& nc : netCands) {
                        addCand(nc.text, nc.annotation.empty() ? L"ネット・動画" : nc.annotation, false, false, false, false);
                    }
                } else {
                    deferredNetCands = std::move(netCands);
                }
            }
        }
        if (!isEn && !addedMixed && _mappedExtra.IsOpen() && !reading.empty()) {
            std::vector<MappedCandEntry> exCands;
            if (GetDictionary().Extra().Lookup(reading, exCands, 6) && !exCands.empty()) {
                if (reading.size() >= 3 && !ambigTrending && !isEverydayOverride && !isCoreLmWord && !IsNaturalHiraganaWord(reading)) {
                    exactNetHit = true;
                    for (const auto& ec : exCands) {
                        addCand(ec.text, ec.annotation.empty() ? L"実用・専門" : ec.annotation, false, false, false, false);
                    }
                } else {
                    for (auto& ec : exCands) deferredNetCands.push_back(std::move(ec));
                }
            }
        }
        // 4.05. Unambiguous trending / net-dict / extra-dict prefix + suffix/verb disambiguation
        if (!exactTrending && !exactNetHit && !ambigTrending && !isEn && !addedMixed && !hasLeftoverAscii && reading.size() >= 4) {
            bool hasTrendingPrefix = false;
            size_t maxP = std::min((size_t)16, reading.size() - 1);
            for (size_t plen = maxP; plen >= 3; --plen) {
                std::wstring_view psv(reading.data(), plen);
                const auto* pte = AddyTrending::Find(psv);
                if (pte != nullptr && !pte->ambiguous) {
                    hasTrendingPrefix = true;
                    break;
                }
                if ((pte == nullptr || !pte->ambiguous) &&
                    ((_mappedNet.IsOpen() && _mappedNet.Contains(psv)) ||
                     (_mappedExtra.IsOpen() && _mappedExtra.Contains(psv)))) {
                    hasTrendingPrefix = true;
                    break;
                }
            }
            if (hasTrendingPrefix) {
                const auto* tpv = plainViterbi();
                if (tpv && tpv->size() >= 2) {
                    const auto& tvpath = *tpv;
                    std::wstring tvSent;
                    for (const auto& nd : tvpath) tvSent += nd.surface;
                    if (!tvSent.empty() && tvSent != reading) {
                        addCand(tvSent, L"流行・文脈", false, false, false, false);
                    }
                }
            }
        }
        std::wstring freqTop;
        if (!isEn && !addedMixed && LookupFrequentPhrase(reading, freqTop)) {
            addCand(freqTop, L"慣用句", false, false, false, false);
        }
        if (isEverydayOverride && !freqOverrideCheck.empty()) {
            addCand(freqOverrideCheck, L"", false, false, false, false);
        }
        bool foundInSystem = exactNetHit;
        const bool readingHasDigit = ContainsAnyDigit(reading);
        if (_mappedJp.IsOpen() && !reading.empty()) {
            std::vector<MappedCandEntry> mc;
            if (GetDictionary().Japanese().Lookup(reading, mc, (size_t)effectiveMax)) {
                foundInSystem = true;
                // Re-rank system candidates by everyday real-life usage frequency (NOT raw dictionary addition order!)
                std::stable_sort(mc.begin(), mc.end(), [&](const MappedCandEntry& a, const MappedCandEntry& b) {
                    return EverydayCandidateRankScore(reading, a.text, a.annotation, readingHasDigit)
                         < EverydayCandidateRankScore(reading, b.text, b.annotation, readingHasDigit);
                });
                bool insertedAmbig = false;
                for (size_t mi = 0; mi < mc.size(); ++mi) {
                    addCand(mc[mi].text, mc[mi].annotation, false, false, false, false);
                    if (!insertedAmbig) {
                        if (ambigTrending) {
                            addCand(ambigTrending->primary, L"流行・略語", false, false, false, false);
                            if (ambigTrending->secondary && ambigTrending->secondary[0] != L'\0') {
                                addCand(ambigTrending->secondary, L"流行・略語", false, false, false, false);
                            }
                            ambigTrending = nullptr;
                        }
                        if (!deferredNetCands.empty()) {
                            for (const auto& nc : deferredNetCands) {
                                addCand(nc.text, nc.annotation.empty() ? L"ネット・動画" : nc.annotation, false, false, false, false);
                            }
                            deferredNetCands.clear();
                        }
                        if (enableDynamicConvert) {
                            AddDynamicConversions(reading, rawAscii, addCand);
                            AddSemanticEmojiAndSymbols(reading, addCand);
                            AddKatakanaEnglishSuggestions(reading, addCand);
                        }
                        insertedAmbig = true;
                    }
                }
            }
        } else {
            auto sit = _systemDict.find(reading);
            if (sit != _systemDict.end()) {
                foundInSystem = true;
                for (const auto& item : sit->second) {
                    addCand(item.text, item.annotation, false, false, false, false);
                }
            }
        }
        if (ambigTrending) {
            addCand(ambigTrending->primary, L"流行・略語", false, false, false, false);
            if (ambigTrending->secondary && ambigTrending->secondary[0] != L'\0') {
                addCand(ambigTrending->secondary, L"流行・略語", false, false, false, false);
            }
        }
        if (!deferredNetCands.empty()) {
            for (const auto& nc : deferredNetCands) {
                addCand(nc.text, nc.annotation.empty() ? L"ネット・動画" : nc.annotation, false, false, false, false);
            }
            deferredNetCands.clear();
        }
        if (enableDynamicConvert && !foundInSystem) {
            AddDynamicConversions(reading, rawAscii, addCand);
            AddKatakanaEnglishSuggestions(reading, addCand);
        }

        // 4.2. Mozc-style Viterbi DP Whole-Sentence Lattice Conversion (with 3-Best N-Best alternatives!)
        // Honors UserDict & Learning words INSIDE multi-clause sentences (something MS-IME alone cannot do!)
        std::wstring viterbiSentence2;
        std::wstring viterbiSentence3;
        if (!viterbiRan && !foundInSystem && !isEn && !addedMixed && !hasLeftoverAscii && reading.size() >= 2) {
            const auto* pv = plainViterbi();
            if (pv && !pv->empty()) {
                const auto& vpath = *pv;
                viterbiRan = true;
                std::unordered_set<std::wstring> topContentSurfs;
                for (const auto& nd : vpath) {
                    if (nd.kind == 1) viterbiHasUserOrLearn = true;
                    if (nd.kind == 2 && nd.reading.size() >= 2) topContentSurfs.insert(nd.surface);
                    viterbiSentence += nd.surface;
                }
                if (viterbiSentence == reading) {
                    viterbiPrefersHiragana = true;
                } else if (viterbiHasUserOrLearn && !viterbiSentence.empty()) {
                    addCand(viterbiSentence, L"文脈変換", true, false, false, false);
                }
                // Compute 2nd-best & 3rd-best distinct Viterbi sentence alternatives when sentence has >= 4 chars
                if (reading.size() >= 4 && !topContentSurfs.empty()) {
                    std::vector<ViterbiNode> vpath2;
                    if (ViterbiDecode(reading, vpath2, false, enableLearning, &topContentSurfs) && !vpath2.empty()) {
                        for (const auto& nd : vpath2) {
                            viterbiSentence2 += nd.surface;
                            if (nd.kind == 2 && nd.reading.size() >= 2) topContentSurfs.insert(nd.surface);
                        }
                        if (viterbiSentence2 == viterbiSentence || viterbiSentence2 == reading) {
                            viterbiSentence2.clear();
                        } else if (reading.size() >= 6) {
                            std::vector<ViterbiNode> vpath3;
                            if (ViterbiDecode(reading, vpath3, false, enableLearning, &topContentSurfs) && !vpath3.empty()) {
                                for (const auto& nd : vpath3) viterbiSentence3 += nd.surface;
                                if (viterbiSentence3 == viterbiSentence || viterbiSentence3 == viterbiSentence2 || viterbiSentence3 == reading) {
                                    viterbiSentence3.clear();
                                }
                            }
                        }
                    }
                }
            }
        }

        // 4.5. Typo Auto-Correct fallback when reading wasn't found in dictionary (e.g. にほんこ->日本語, がこう->学校)
        if (autoCorrectTypo && !isEn && !addedMixed && !foundInSystem && !hasLeftoverAscii && reading.size() >= 2 && viterbiSentence.empty()) {
            AddTypoCorrections(reading, rawAscii, addCand, 3);
        }

        // 5. Windows MS-IME IFELanguage fallback
        if (useMsImeFallback && !reading.empty() && !isEn && !hasLeftoverAscii) {
            QueryMsIme(reading, [&](const std::wstring& t, const std::wstring& a) {
                addCand(t, a, false, false, false, false);
            });
        }

        // 5.2. Add Viterbi DP whole-sentence candidates (#1 best + #2 N-best alternative!)
        if (!viterbiSentence.empty() && !viterbiHasUserOrLearn && viterbiSentence != reading) {
            addCand(viterbiSentence, L"ビタビ変換", false, false, false, false);
        } else if (viterbiPrefersHiragana && result.empty()) {
            addCand(reading, L"ひらがな", false, false, false, false);
        }
        if (!viterbiSentence2.empty()) {
            addCand(viterbiSentence2, L"別候補", false, false, false, false);
        }
        if (!viterbiSentence3.empty()) {
            addCand(viterbiSentence3, L"別候補", false, false, false, false);
        }

        // 5.5. Secondary typo corrections if Viterbi ran on a typo-like reading with unknown chars
        if (autoCorrectTypo && !isEn && !addedMixed && !foundInSystem && !hasLeftoverAscii && reading.size() >= 2 && !viterbiSentence.empty()) {
            AddTypoCorrections(reading, rawAscii, addCand, 2);
        }

        // 5.55. Real-Time Predictive Completion (UserDict -> Learning -> Everyday Phrases -> Net Dict)
        if (enablePrediction && !isMathExpr && !isEn && !addedMixed && !hasLeftoverAscii && reading.size() >= 2 && reading.size() <= 10) {
            AddPredictiveCandidates(reading, enableLearning, addCand, 4);
        }

        // 5.6. Prefix / Related / Non-standalone reading completion (only when we still have few candidates!)
        int prefixTarget = std::min(maxCandidates, 6);
        if (_mappedJp.IsOpen() && !isMathExpr && !isEn && !reading.empty() && reading.size() >= 2 && (int)result.size() < prefixTarget) {
            std::vector<MappedCandEntry> prefCands;
            if (GetDictionary().Japanese().LookupPrefix(reading, prefCands, (size_t)(prefixTarget - result.size()))) {
                for (const auto& item : prefCands) {
                    if (!readingHasDigit && ContainsAnyDigit(item.text)) continue; // Never inject mysterious numbers via prefix!
                    addCand(item.text, item.annotation, false, false, false, false);
                }
            }
        }

        // 6. Hiragana & Katakana fallbacks (NEVER promote raw Katakana to #1 when no Kanji match existed!)
        if (!reading.empty()) {
            std::wstring kata = RomajiConverter::HiraganaToKatakana(reading);
            if (result.empty()) {
                addCand(reading, L"ひらがな", false, false, false, false);
                if (kata != reading) {
                    addCand(kata, L"カタカナ", false, false, false, false);
                }
            } else {
                if (kata != reading) {
                    addCand(kata, L"カタカナ", false, false, false, false);
                }
                addCand(reading, L"ひらがな", false, false, false, false);
            }
        }

        // 7. Direct ASCII fallback
        if (!rawAscii.empty() && rawAscii != reading) {
            addCand(rawAscii, L"英字", false, false, false, false);
        }

        // 7.5. pre.13 sim: clause-level #1 sanity pass (never overrides user dictionary / personal learning)
        const std::wstring plainContext = prevContext;
        const std::wstring numeralContext = Digit1210(4) && AddyUsageTable::HasDigit(prevContext) ? AddyUsageTable::Numerals(prevContext) : std::wstring();
        std::wstring passText;
        if (passLogOn) if (const auto* h = CurrentHint134(reading)) passText = *h;
        const auto passed = [&](const wchar_t* id) {
            if (!passLogOn || result.empty()) return;
            if (!passText.empty() && passText != result[0].text) {
                PassRecord r{ reading, id, passText, result[0].text };
                std::wstring before, after;
                Around1210(reading, plainContext, before, after);
                r.ctx = ContextFor1210(before, r.now, r.was, after, &r.own);
                r.model = ModelGap1211(reading, r.now, r.was);
                double odds = 0.0;
                if (RankOdds1211(reading, plainContext, r.now, r.was, odds)) r.odds = (int)std::lround((std::max)(-90.0, (std::min)(90.0, odds)) * 1000.0);
                passLog.push_back(std::move(r));
            }
            passText = result[0].text;
        };
        // v1.2.11 (ADDY_TUNE guard1211, bits; 0 = as v1.2.10): what a rule makes of a clause is weighed against what the usage table
        // and the model say about it (RuleTrust.h); where they speak clearly against it, the text before the rule comes back
        // (翌日|以降に, not 意向に; 電気とガスと, not ガスト; 好きな|曲が, not 局が; なかなか, not 泣かなか).
        //   1 = PolishTopCandidate (against the text of the whole-sentence conversion), 2 = nouns by the whole sentence,
        //   4 = verbs, 8 = one-Kanji nouns, 16 = Katakana, 32 = spelling
        const int guard = _mappedUse.IsOpen() ? Tune(L"guard1211", 0x7fffffff) : 0;
        std::wstring guardText, guardBefore, guardAfter;
        bool guardAround = false;
        if ((guard & 1) && !_clauseHints.empty() && GetTickCount64() - _clauseHintsTick < 120000)
            if (const auto* h = CurrentHint134(reading)) guardText = *h;
        _polishRule = AddyTrust::Other;
        const auto unguarded = [&] { guardText = result.empty() ? std::wstring() : result[0].text; };
        const auto guarded = [&](int bit, AddyTrust::Kind kind = AddyTrust::Other) {
            if (!(guard & bit) || result.empty() || guardText.empty() || guardText == result[0].text) return;
            const CandidateItem& top = result[0];
            if (top.isUserWord || top.isLearned || top.isAutoEnglish || top.annotation == L"学習" || top.annotation == L"連想学習" || (top.annotation == L"流行・ネット" && kind != AddyTrust::Net) ||
                top.annotation == L"日英混合") return;
            if (!guardAround && !(bit & 48)) { Around1210(reading, plainContext, guardBefore, guardAfter); guardAround = true; }
            // (typed alone: Addy's own first word stayed until the table had weights for one clause on its own; soloOdds = 1/1000 nat)
            const bool single = _rankSolo && guardBefore.empty() && guardAfter.empty() && !(bit & 48) && SoloOn(4);
            if (bit == 1 && guardBefore.empty() && guardAfter.empty() && !single) return;
            if (Tune(L"vocab131", 1) && Tune(L"keep131", 1) && LosesWord131(reading, guardText, top.text, (bit & 48) != 0)) {
            } else if (MisreadIn1211(reading, guardText)) { // (おうかみが -> 狼が: the rules know the reading only as it was typed)
            } else if (bit & 48) { // spelling: only the words of Undo1211.inc
                if (!KeepsSpelling1211(guardText, top.text)) return;
            } else {
                double own = 0.0;
                const double ctx = ContextFor1210(guardBefore, top.text, guardText, guardAfter, &own);
                double odds = 0.0;
                const bool ranked = RankOdds1211(reading, plainContext, top.text, guardText, odds);
                if (single) { if (!ranked || odds * 1000.0 >= -Tune(L"soloOdds", 0) || OfNetLists(reading, top.text)) return; }
                else if (kind == AddyTrust::Net && !ranked) return; // (a word the model does not know)
                else if (AddyTrust::Score(kind, ctx, own, ModelGap1211(reading, top.text, guardText), ranked, odds, Tune(L"trust132", 1) != 0) * 1000.0 >= Tune(L"guardShift", 0)) return;
            }
            size_t k = 1;
            while (k < result.size() && result[k].text != guardText) ++k;
            CandidateItem it = k < result.size() ? std::move(result[k]) : CandidateItem{ guardText, L"文脈", false, false, false, false };
            if (k < result.size()) result.erase(result.begin() + (std::ptrdiff_t)k);
            result.insert(result.begin(), std::move(it));
        };
        {
        const std::wstring& prevContext = numeralContext.empty() ? plainContext : numeralContext;
        const std::wstring unpolished = result.empty() ? std::wstring() : result[0].text;
        PolishTopCandidate(reading, prevContext, result, useMsImeFallback);
        if (!result.empty() && result[0].text == unpolished) _polishRule = AddyTrust::Weak; // (Addy's own list, not a rule)
        if (!result.empty() && result[0].annotation == L"流行・ネット") _polishRule = AddyTrust::Net;
        static constexpr const wchar_t* kPolish[] = { L"polish0", L"polish1", L"polish2", L"polish3", L"polish4", L"polish5" };
        passed(kPolish[(std::min)((int)_polishRule, 5)]);
        guarded(1, _polishRule);
        ApplyDigitHint1210(reading, result);
        ApplyThru131(reading, plainContext, result);
        passed(L"digit");
        // (the #1 text before the notation passes: ApplyVerb128b does not undo what they rewrote)
        const std::wstring preNotation = result.empty() ? std::wstring() : result[0].text;
        // 7.6. v1.2.4: everyday notation of the #1 candidate (never overrides user dictionary / personal learning)
        unguarded();
        ApplyNotationPrefs(reading, result); passed(L"nprefs");
        guarded(32);
        // 7.7. v1.2.7: notation rules conditioned on the neighbouring kana (ADDY_TUNE nota127=0 turns them off)
        unguarded();
        ApplyNotationGrammar127(reading, prevContext, result); passed(L"n127");
        guarded(32);
        // 7.8. v1.2.8: notation as the expected texts of several sets write it (ADDY_TUNE nota128, a sum of bits)
        unguarded();
        ApplyNotation128(reading, prevContext, result); passed(L"n128");
        guarded(32);
        // 7.9. v1.2.8 wave 2: okurigana of compound nouns, お話しする, ほか and words (ADDY_TUNE nota128b, a sum of bits)
        unguarded();
        ApplyNotation128b(reading, prevContext, result); passed(L"n128b");
        guarded(32);
        // 7.9b. v1.2.9: non-jouyou Kanji and readings outside the jouyou table in Kana (ADDY_TUNE nota129, a sum of bits)
        unguarded();
        ApplyNotation129(reading, prevContext, result); passed(L"n129");
        guarded(32);
        // 7.9c. v1.2.10: Kanji or Hiragana and okurigana by the type of word and the words around it (ADDY_TUNE nota1210, a sum
        //       of bits, Notation1210.h)
        unguarded();
        ApplyNotation1210(reading, prevContext, result); passed(L"n1210");
        guarded(32);
        std::wstring kana132, kept132; // the text with the Kana spelling, and the one with the Kanji that it belongs to
        const auto keep132 = [&](const std::wstring& was) {
            std::wstring kana;
            KeepKanji132(was, result, kana);
            if (!kana.empty()) { kana132 = kana; kept132 = result[0].text; }
        };
        keep132(preNotation); passed(L"keep132");
        ApplyStreet131(reading, prevContext, result); passed(L"st131"); // v1.3.1: the names of streets
        // 7.10. v1.2.8 wave 2: verbs decided by the grammar around them (ADDY_TUNE verb128b, a sum of bits).
        //       Runs after every notation pass, so it leaves alone what they rewrote (compared with preNotation).
        unguarded();
        ApplyVerb128b(reading, prevContext, result, preNotation); passed(L"v128b");
        guarded(4, AddyTrust::Verb128);
        // 7.10b. v1.2.9: verb homophones by the kind of noun they take and the sentence pattern (ADDY_TUNE vsense129, VerbSense.h)
        unguarded();
        ApplyVerbSense129(reading, prevContext, result, preNotation); passed(L"v129");
        guarded(4, AddyTrust::Verb129);
        // 7.10d. v1.2.10: more verb homophones by nouns, cues and sentence patterns (ADDY_TUNE verb1210, VerbSense.h)
        unguarded();
        ApplyVerbSense1210(reading, prevContext, result, preNotation); passed(L"v1210");
        guarded(4, AddyTrust::Verb1210);
        // 7.10c. v1.2.10: one-Kanji nouns and noun suffixes by the words around them (ADDY_TUNE noun1210, NounSense.h)
        unguarded();
        ApplyNounSense1210(reading, prevContext, result); passed(L"noun1210");
        guarded(8, AddyTrust::Noun);
        // 7.11. v1.2.9: Hiragana / Katakana / Latin letters by the kind of word (ADDY_TUNE kata129, a sum of bits).
        unguarded();
        const std::wstring preKata132 = result.empty() ? std::wstring() : result[0].text;
        ApplyKata129(reading, prevContext, result); passed(L"k129");
        guarded(16);
        // 7.11b. v1.2.10: Katakana / Hiragana / Kanji by the kind of word and the topic (ADDY_TUNE kata1210, KataSense.h)
        unguarded();
        ApplyKata1210(reading, prevContext, result); passed(L"k1210");
        guarded(16);
        keep132(preKata132); passed(L"keep132k");
        // 7.12. v1.2.9 (ADDY_TUNE seg129 bit 4): the clause passes must not leave a whole noun followed by Kana that
        // cannot follow a noun (地下|くの). If the #1 does and the sentence conversion's rendering does not, the latter.
        if ((Tune(L"seg129", 255) & 4) && !result.empty() && !result[0].isUserWord && _mappedStat.IsOpen() && !(Digit1210(4) && ContainsAnyDigit(reading)) &&
            !_clauseHints.empty() && GetTickCount64() - _clauseHintsTick < 120000) {
            const std::wstring* hint = CurrentHint134(reading);
            if (hint && !hint->empty() && *hint != result[0].text && NounTailBad129(reading, result[0].text) &&
                !NounTailBad129(reading, *hint)) {
                size_t k = 1;
                while (k < result.size() && result[k].text != *hint) ++k;
                if (k < result.size()) {
                    CandidateItem it = std::move(result[k]);
                    result.erase(result.begin() + (std::ptrdiff_t)k);
                    result.insert(result.begin(), std::move(it));
                } else {
                    result.insert(result.begin(), CandidateItem{ *hint, L"文脈", false, false, false, false });
                }
            }
        }

        // 7.12b. v1.2.10 (ADDY_TUNE seg1210 bit 128): 〜た|みたい is the auxiliary.
        ApplySeg1210(reading, prevContext, result); passed(L"seg");

        // 7.13. v1.2.10: nouns of one reading by the whole sentence (ADDY_TUNE topic1210, a sum of bits, HomoNoun.h)
        unguarded();
        ApplyHomoNoun1210(reading, prevContext, result); passed(L"homo");
        guarded(2, AddyTrust::Homo);
        // 7.14. v1.2.10: odd spellings (curated1210 bit 64)
        const std::wstring preOdd132 = result.empty() ? std::wstring() : result[0].text;
        ApplyNotation1210b(reading, prevContext, result);
        keep132(preOdd132); passed(L"n1210b");
        // 7.15. v1.2.10: what the user chose before (learn1210)
        if (enableLearning && !isMathExpr && !isEn && !addedMixed) ApplyLearned1210(reading, plainContext, result);
        // 7.16. v1.2.10: the other spellings of the clause (list1210)
        if (!isMathExpr && !isEn && !addedMixed) {
            FillList1210(reading, prevContext, result);
            if (!result.empty() && _mappedStat.IsOpen() && Tune(L"keepKanji132", 1) && kept132.empty()) KeepAlone133(reading, plainContext, result, kana132, kept132);
            if (!result.empty() && _mappedStat.IsOpen() && Tune(L"keepKanji132", 1)) KanaSecond132(result[0].text == kept132 ? kana132 : InKana132(reading, result[0].text), result);
            if (_mappedStat.IsOpen()) {
                ReviewChoice135(reading, plainContext, result, enableLearning);
                const bool place=ReviewPlaces136(reading, result, enableLearning);
                ReviewSpan137(reading, plainContext, result, enableLearning, place);
                ReviewLexical138(reading, plainContext, result, enableLearning);
                ReviewGrammar137(reading, plainContext, result, enableLearning);
                OfferInitialism134(reading, result, enableLearning);
                OfferName134(reading, result, enableLearning);
                OfferShort135(reading, plainContext, result, enableLearning);
                ReviewEndings137(reading, plainContext, result, enableLearning);
            }
        }
        }

        // 8. Apply user right-click candidate priority preferences (Pin Top / Demote Bottom / Hide)
        if (!_candPrefs.empty() && !reading.empty()) {
            auto pit = _candPrefs.find(reading);
            if (pit != _candPrefs.end() && !pit->second.empty()) {
                const auto& pmap = pit->second;
                std::vector<CandidateItem> pinned;
                std::vector<CandidateItem> normal;
                std::vector<CandidateItem> demoted;
                for (auto& item : result) {
                    auto it = pmap.find(item.text);
                    if (it != pmap.end()) {
                        if (it->second == -2) {
                            continue; // Hidden!
                        } else if (it->second > 0) {
                            if (item.annotation.empty()) item.annotation = L"固定";
                            pinned.push_back(std::move(item));
                            continue;
                        } else if (it->second == -1) {
                            if (item.annotation.empty()) item.annotation = L"降格";
                            demoted.push_back(std::move(item));
                            continue;
                        }
                    }
                    normal.push_back(std::move(item));
                }
                std::vector<CandidateItem> reordered;
                reordered.reserve(pinned.size() + normal.size() + demoted.size());
                for (auto& x : pinned) reordered.push_back(std::move(x));
                for (auto& x : normal) reordered.push_back(std::move(x));
                for (auto& x : demoted) reordered.push_back(std::move(x));
                // If every choice was hidden, the caller shows the raw
                // reading. Returning the old vector would undo the hides.
                result = std::move(reordered);
            }
        }

        if ((int)result.size() > effectiveMax) {
            result.resize(effectiveMax);
        }
        return result;
    }

    // Right-click candidate preference adjustment:
    // action == 1: Pin to top, action == -1: Demote to bottom, action == -2: Hide, action == 0: Reset reading prefs
    void AdjustCandidatePref(const std::wstring& reading, const std::wstring& surface, int action) {
        if (reading.empty()) return;
        ReloadCandPrefsIfChanged(true);
        if (action<=0) ReloadLearningIfChanged(true);
        if (action == 0) {
            _candPrefs.erase(reading);
            _learningDict.erase(reading);
            const bool learned = _learningStats.erase(reading) > 0;
            _prefsDirty = true; _mixed.kind = -1;
            if (Learn1210(1)) {
                ForgetPairs138(reading,L"",L"");
                if (learned) SaveLearning1210();
            }
        } else if (!surface.empty()) {
            if (action == 1) {
                // Demote any previously pinned item for this reading so the newly pinned one is #1
                auto& pmap = _candPrefs[reading];
                for (auto it = pmap.begin(); it != pmap.end(); ) {
                    if (it->second > 0 && it->first != surface) it = pmap.erase(it);
                    else ++it;
                }
                pmap[surface] = 1;
            } else if (action == -1 || action == -2) {
                _candPrefs[reading][surface] = action;
                // Remove from in-memory learning if previously learned
                auto lit = _learningDict.find(reading);
                if (lit != _learningDict.end()) {
                    auto& vec = lit->second;
                    vec.erase(std::remove(vec.begin(), vec.end(), surface), vec.end());
                }
                if (Learn1210(1)) { // v1.2.10: what the user does not want to see is no preference any more
                    auto sit = _learningStats.find(reading);
                    if (sit != _learningStats.end() && sit->second.erase(surface)) { _prefsDirty = true; _mixed.kind = -1; SaveLearning1210(); }
                    ForgetPairs138(reading,surface,L"");
                }
            }
        }
        _mixed.kind = -1;
        SaveCandPrefs();
    }

    size_t GetTotalBuiltInWordCount() const {
        if (_mappedJp.IsOpen() || _mappedEn.IsOpen() || _mappedNet.IsOpen() || _mappedExtra.IsOpen()) {
            return (size_t)_mappedJp.TotalEntries() + (size_t)_mappedEn.WordCount() +
                   (size_t)_mappedNet.TotalEntries() + (size_t)_mappedExtra.TotalEntries();
        }
        size_t total = _englishWords.size();
        for (const auto& kv : _systemDict) total += kv.second.size();
        return total;
    }

private:
    AddyContextModel::Workspace _glyphWork138;
    AddyContextModel::Workspace _spanWork137;
    std::vector<std::wstring> _shortText135;
    mutable AddyContextModel::Workspace _contextWork134;
    std::unordered_map<std::wstring, std::vector<CandidateItem>> _userDict;
    std::unordered_map<std::wstring, std::vector<CandidateItem>> _userKeyDict;
    std::unordered_map<std::wstring, std::unordered_map<std::wstring, LearningStat>> _learningStats;
    std::unordered_map<std::wstring, std::vector<std::wstring>> _learningDict;
    std::unordered_map<std::wstring, std::unordered_map<std::wstring, std::wstring>> _bigramLearn;
    std::unordered_map<std::wstring, std::unordered_map<std::wstring, std::wstring>> _bigramChosen; // v1.2.10: ... of these the ones taken from the list
    std::vector<AddyLearn::Prefer> _prefs;                          // v1.2.10: built from _learningStats (Prefs1210)
    std::unordered_map<std::wstring, AddyLearn::Prefer> _preferOf;  // ... one entry each, kept
    bool _prefsDirty = true;
    std::vector<Spellings1210> _spellings;                          // v1.2.10: see SpellingsOf1210
    struct { std::wstring raw; int kind = -1; bool ok = false; std::wstring canonical, exact; ULONGLONG tick = 0; bool slip = false; } _mixed; // v1.2.10: the latest TryMixedSentenceConvert()
    mutable struct { std::wstring raw; std::vector<MixedPart> parts; bool ok = false, slip = false; } _split; // v1.2.10: ... and SplitMixed1210()
    std::unordered_map<std::wstring, std::vector<CandidateItem>> _systemDict;
    std::unordered_map<std::wstring, std::unordered_map<std::wstring, int>> _candPrefs;
    std::unordered_set<std::wstring> _englishWords;
    RomajiConverter _romajiHelper;
    FILETIME _lastDictWrite = {};
    FILETIME _lastLearnWrite = {};
    FILETIME _lastBigramWrite = {};
    FILETIME _lastPrefWrite = {};
    ULONGLONG _lastUserCheckTick = 0;
    ULONGLONG _lastLearnCheckTick = 0;
    ULONGLONG _lastPrefCheckTick = 0;
    std::unordered_map<std::wstring, std::vector<std::wstring>> _msImeCache;
    // pre.13 sim: per-clause surfaces of MS-IME's WHOLE-sentence conversion from the latest SegmentIntoClauses()
    // (sentence context that a per-clause lookup cannot see: 髪を/庭の/定時で/来期の/気にしないで).
    std::vector<std::pair<std::wstring, std::wstring>> _clauseHints;
    std::vector<std::pair<std::wstring, std::wstring>> _digitHints; // v1.2.10: the hints of the clauses with digits, as they are written
    std::vector<std::wstring> _clauseList; // the clause split of the same sentence (for "is this the last clause")
    size_t _clausePos134 = std::wstring::npos;
    ULONGLONG _clauseHintsTick = 0; // hints expire so a later, unrelated conversion never sees them
    // v1.2.4: the clauses of the latest SegmentIntoClauses() that hold a Kana numeral phrase (ApplyNumberPhrases):
    // their sentence hint is final, no collocation / grammar rule replaces it.
    std::unordered_set<std::wstring> _numClauses;
    // High-water mark of every reading key ever inserted into _userDict / _learningDict / _bigramLearn
    // (monotonic, so Viterbi common-prefix pruning never cuts a user/learned word, even after reloads).
    size_t _maxDynKeyLen = 0;
    void NoteDynKeyLen(size_t len) { if (len > _maxDynKeyLen) _maxDynKeyLen = len; }
    bool _systemDictLoaded = false;
    IAddyFELanguage* _feLang = nullptr;
    bool _feLangAttempted = false;

    template<typename Fn>
    void AddTypoCorrections(const std::wstring& reading, const std::wstring& rawAscii, Fn&& addCand, int maxFixes) {
        int added = 0;
        std::unordered_set<std::wstring> triedKana;
        triedKana.insert(reading);

        auto tryKana = [&](const std::wstring& candKana) -> bool {
            if (added >= maxFixes || candKana.empty()) return false;
            if (!triedKana.insert(candKana).second) return false;
            std::wstring top;
            if (LookupFrequentTopOverride(candKana, top) && !top.empty()) {
                addCand(top, L"自動補正", false, false, true, false);
                ++added;
                return true;
            }
            if (_mappedJp.IsOpen() && _mappedJp.LookupTop(candKana, top) && !top.empty()) {
                addCand(top, L"自動補正", false, false, true, false);
                ++added;
                return true;
            }
            auto sit = _systemDict.find(candKana);
            if (sit != _systemDict.end() && !sit->second.empty()) {
                addCand(sit->second[0].text, L"自動補正", false, false, true, false);
                ++added;
                return true;
            }
            return false;
        };

        std::wstring lower = ToLower(rawAscii);

        // A. Romaji-level typo fixes (transposition, extra duplicate char, missing 'n' for ん)
        if (lower.size() >= 3 && lower.size() <= 24) {
            // A1. Adjacent 2-char swap (e.g. nhiongo->nihongo, argiatou->arigatou, yoroskiu->yorosiku)
            for (size_t i = 0; i + 1 < lower.size() && added < maxFixes; ++i) {
                if (lower[i] == lower[i + 1]) continue;
                std::wstring sw = lower;
                std::swap(sw[i], sw[i + 1]);
                std::wstring k;
                if (_romajiHelper.ConvertsCleanlyToKana(sw, k)) {
                    tryKana(k);
                }
            }
            // A2. Delete 1 extra mistyped/doubled char (e.g. nnihongo->nihongo, arigattou->arigatou)
            for (size_t i = 0; i < lower.size() && added < maxFixes; ++i) {
                std::wstring del = lower.substr(0, i) + lower.substr(i + 1);
                std::wstring k;
                if (_romajiHelper.ConvertsCleanlyToKana(del, k)) {
                    tryKana(k);
                }
            }
            // A3. Insert missing 'n' or 'nn' after 'n' (e.g. konitiha -> konnnitiha -> こんにちは)
            for (size_t i = 0; i < lower.size() && added < maxFixes; ++i) {
                if (lower[i] == L'n') {
                    std::wstring ins2 = lower.substr(0, i + 1) + L"nn" + lower.substr(i + 1);
                    std::wstring k2;
                    if (_romajiHelper.ConvertsCleanlyToKana(ins2, k2)) {
                        tryKana(k2);
                    }
                    std::wstring ins = lower.substr(0, i + 1) + L"n" + lower.substr(i + 1);
                    std::wstring k;
                    if (_romajiHelper.ConvertsCleanlyToKana(ins, k)) {
                        tryKana(k);
                    }
                }
            }
            // A4. QWERTY adjacent-key fat-finger substitution (e.g. nihongp->nihongo, ohayiu->おはよう, arigari->ありがとう)
            if (added < maxFixes && lower.size() >= 4 && lower.size() <= 16) {
                static const wchar_t* kQwertyAdj[26] = {
                    L"sqw",  // a
                    L"vng",  // b
                    L"xvd",  // c
                    L"sfec", // d
                    L"wrd",  // e
                    L"dgcr", // f
                    L"fhtv", // g
                    L"gjyn", // h
                    L"uok",  // i
                    L"hkum", // j
                    L"jli",  // k
                    L"ko",   // l
                    L"nj",   // m
                    L"bmh",  // n
                    L"ipl",  // o
                    L"ol",   // p
                    L"wa",   // q
                    L"etf",  // r
                    L"adw",  // s
                    L"ryg",  // t
                    L"yij",  // u
                    L"cbf",  // v
                    L"qes",  // w
                    L"zcd",  // x
                    L"tuh",  // y
                    L"xs"    // z
                };
                for (size_t i = 0; i < lower.size() && added < maxFixes; ++i) {
                    wchar_t c = lower[i];
                    if (c < L'a' || c > L'z') continue;
                    const wchar_t* adj = kQwertyAdj[c - L'a'];
                    for (const wchar_t* p = adj; *p && added < maxFixes; ++p) {
                        std::wstring mod = lower;
                        mod[i] = *p;
                        std::wstring k;
                        if (_romajiHelper.ConvertsCleanlyToKana(mod, k) && k.size() >= 2) {
                            tryKana(k);
                        }
                    }
                }
            }
        }

        // B. Hiragana-level dakuten/handakuten & sokuon fixes (e.g. にほんこ->にほんご, てんぎ->てんき, がこう->がっこう)
        if (added < maxFixes && reading.size() >= 2 && reading.size() <= 16) {
            struct KanaGroup { const wchar_t* chars; };
            static const KanaGroup kGroups[] = {
                { L"かが" }, { L"きぎ" }, { L"くぐ" }, { L"けげ" }, { L"こご" },
                { L"さざ" }, { L"しじ" }, { L"すず" }, { L"せぜ" }, { L"そぞ" },
                { L"ただ" }, { L"ちぢ" }, { L"つづっ" }, { L"てで" }, { L"とど" },
                { L"はばぱ" }, { L"ひびぴ" }, { L"ふぶぷ" }, { L"へべぺ" }, { L"ほぼぽ" }
            };
            for (size_t i = 0; i < reading.size() && added < maxFixes; ++i) {
                wchar_t ch = reading[i];
                for (const auto& grp : kGroups) {
                    if (wcschr(grp.chars, ch) != nullptr) {
                        for (const wchar_t* q = grp.chars; *q && added < maxFixes; ++q) {
                            if (*q == ch) continue;
                            std::wstring mod = reading;
                            mod[i] = *q;
                            tryKana(mod);
                        }
                        break;
                    }
                }
            }
            // B2. Missing sokuon 'っ' insertion (e.g. がこう -> がっこう)
            for (size_t i = 1; i < reading.size() && added < maxFixes; ++i) {
                std::wstring mod = reading.substr(0, i) + L"っ" + reading.substr(i);
                tryKana(mod);
            }
        }
    }

    // An editor or the settings application can be replacing a file.
    // Mark a revision as loaded only after reading the complete file.
    static bool ReadProfileFile(const std::wstring& path, std::string& utf8, DWORD limit=4*1024*1024) {
        HANDLE hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hFile == INVALID_HANDLE_VALUE) return false;
        const DWORD size = GetFileSize(hFile, nullptr);
        if (size == INVALID_FILE_SIZE || size > limit) { CloseHandle(hFile); return false; }
        utf8.resize(size);
        DWORD readBytes = 0;
        const bool ok = !size || (ReadFile(hFile, utf8.data(), size, &readBytes, nullptr) && readBytes==size);
        CloseHandle(hFile);
        return ok;
    }

    static bool ProfileFileMissing() {
        const DWORD error = GetLastError();
        return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
    }

    void ReloadBigramLearningIfChanged() {
        std::wstring bpath = SettingsManager::GetBigramLearningPath();
        WIN32_FILE_ATTRIBUTE_DATA fad = {};
        if (!GetFileAttributesExW(bpath.c_str(), GetFileExInfoStandard, &fad)) {
            if (!ProfileFileMissing()) return;
            if (_lastBigramWrite.dwLowDateTime || _lastBigramWrite.dwHighDateTime) _mixed.kind = -1;
            _bigramLearn.clear();
            _bigramChosen.clear();
            _lastBigramWrite = {};
            return;
        }
        if (fad.ftLastWriteTime.dwLowDateTime == _lastBigramWrite.dwLowDateTime &&
            fad.ftLastWriteTime.dwHighDateTime == _lastBigramWrite.dwHighDateTime) return;
        std::string utf8;
        if (!ReadProfileFile(bpath,utf8)) return;
        _lastBigramWrite = fad.ftLastWriteTime;
        _mixed.kind = -1;

        _bigramLearn.clear();
        _bigramChosen.clear();
        std::wstring content = SettingsManager::Utf8ToWide(utf8);
        const wchar_t* p = content.c_str();
        const wchar_t* end = p + content.size();
        while (p < end) {
            const wchar_t* lineEnd = p;
            while (lineEnd < end && *lineEnd != L'\n') ++lineEnd;
            const wchar_t* trimEnd = lineEnd;
            if (trimEnd > p && *(trimEnd - 1) == L'\r') --trimEnd;
            if (trimEnd > p && *p != L'#') {
                std::vector<std::wstring> cols;
                const wchar_t* cur = p;
                while (cur <= trimEnd) {
                    const wchar_t* tab = cur;
                    while (tab < trimEnd && *tab != L'\t') ++tab;
                    cols.emplace_back(cur, tab - cur);
                    if (tab == trimEnd) break;
                    cur = tab + 1;
                }
                if (cols.size() >= 3 && !cols[0].empty() && !cols[1].empty() && !cols[2].empty()) {
                    NoteDynKeyLen(cols[1].size());
                    _bigramLearn[cols[0]][cols[1]] = cols[2];
                    if (cols.size() >= 4 && cols[3] == L"1") _bigramChosen[cols[0]][cols[1]] = cols[2]; // v1.2.10
                }
            }
            p = (lineEnd < end) ? (lineEnd + 1) : end;
        }
    }

    void ReloadLearningIfChanged(bool force=false) {
        ULONGLONG nowTick = GetTickCount64();
        if (!force && _lastLearnCheckTick != 0 && (nowTick - _lastLearnCheckTick) < 500) return;
        _lastLearnCheckTick = nowTick;

        ReloadBigramLearningIfChanged();

        std::wstring path = SettingsManager::GetLearningPath();
        WIN32_FILE_ATTRIBUTE_DATA fad = {};
        if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad)) {
            if (!ProfileFileMissing()) return;
            if (_lastLearnWrite.dwLowDateTime || _lastLearnWrite.dwHighDateTime) _mixed.kind = -1;
            _learningDict.clear();
            if (Learn1210(1)) _learningStats.clear();
            _prefsDirty = true; _mixed.kind = -1;
            _lastLearnWrite = {};
            return;
        }
        if (fad.ftLastWriteTime.dwLowDateTime == _lastLearnWrite.dwLowDateTime &&
            fad.ftLastWriteTime.dwHighDateTime == _lastLearnWrite.dwHighDateTime) return;
        std::string utf8;
        if (!ReadProfileFile(path,utf8)) return;
        _lastLearnWrite = fad.ftLastWriteTime;
        _mixed.kind = -1;

        _learningStats.clear();
        _learningDict.clear();
        _prefsDirty = true; _mixed.kind = -1;
        std::wstring content = SettingsManager::Utf8ToWide(utf8);
        const wchar_t* p = content.c_str();
        const wchar_t* end = p + content.size();
        int64_t seqTs = 1;
        while (p < end) {
            const wchar_t* lineEnd = p;
            while (lineEnd < end && *lineEnd != L'\n') ++lineEnd;
            const wchar_t* trimEnd = lineEnd;
            if (trimEnd > p && *(trimEnd - 1) == L'\r') --trimEnd;
            if (trimEnd > p && *p != L'#') {
                std::vector<std::wstring> cols;
                const wchar_t* cur = p;
                while (cur <= trimEnd) {
                    const wchar_t* tab = cur;
                    while (tab < trimEnd && *tab != L'\t') ++tab;
                    cols.emplace_back(cur, tab - cur);
                    cur = tab + 1;
                }
                const bool chosen = Learn1210(1) && cols.size() >= 5 && !cols[4].empty() && cols[4] != cols[1] && AddyLearn::SafeChoice(cols[0], cols[1]);
                if (cols.size() >= 2 && (chosen || IsSafeToLearn(cols[0], cols[1]))) {
                    int addCount = 1;
                    int64_t ts = seqTs++;
                    if (cols.size() >= 3 && !cols[2].empty()) {
                        int parsed = _wtoi(cols[2].c_str());
                        if (parsed > 0) addCount = parsed;
                    }
                    if (cols.size() >= 4 && !cols[3].empty()) {
                        int64_t parsedTs = _wcstoi64(cols[3].c_str(), nullptr, 10);
                        if (parsedTs > 0) ts = parsedTs;
                    }
                    auto& st = _learningStats[cols[0]][cols[1]];
                    st.count += addCount;
                    if (ts > st.lastTs) st.lastTs = ts;
                    if (chosen) st.instead = cols[4];
                }
            }
            p = (lineEnd < end) ? (lineEnd + 1) : end;
        }
        for (const auto& kv : _learningStats) {
            RebuildRankedLearningForReading(kv.first);
        }
    }

    void ReloadCandPrefsIfChanged(bool force=false) {
        ULONGLONG nowTick = GetTickCount64();
        if (!force && _lastPrefCheckTick != 0 && (nowTick - _lastPrefCheckTick) < 500) return;
        _lastPrefCheckTick = nowTick;

        std::wstring path = SettingsManager::GetCandPrefsPath();
        WIN32_FILE_ATTRIBUTE_DATA fad = {};
        if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad)) {
            if (!ProfileFileMissing()) return;
            if (_lastPrefWrite.dwLowDateTime || _lastPrefWrite.dwHighDateTime) _mixed.kind = -1;
            _candPrefs.clear();
            _lastPrefWrite = {};
            return;
        }
        if (fad.ftLastWriteTime.dwLowDateTime == _lastPrefWrite.dwLowDateTime &&
            fad.ftLastWriteTime.dwHighDateTime == _lastPrefWrite.dwHighDateTime) return;
        std::string utf8;
        if (!ReadProfileFile(path,utf8)) return;
        _lastPrefWrite = fad.ftLastWriteTime;
        _mixed.kind = -1;

        _candPrefs.clear();
        std::wstring content = SettingsManager::Utf8ToWide(utf8);
        const wchar_t* p = content.c_str();
        const wchar_t* end = p + content.size();
        while (p < end) {
            const wchar_t* lineEnd = p;
            while (lineEnd < end && *lineEnd != L'\n') ++lineEnd;
            const wchar_t* trimEnd = lineEnd;
            if (trimEnd > p && *(trimEnd - 1) == L'\r') --trimEnd;
            if (trimEnd > p && *p != L'#') {
                std::vector<std::wstring> cols;
                const wchar_t* cur = p;
                while (cur <= trimEnd) {
                    const wchar_t* tab = cur;
                    while (tab < trimEnd && *tab != L'\t') ++tab;
                    cols.emplace_back(cur, tab - cur);
                    if (tab == trimEnd) break;
                    cur = tab + 1;
                }
                if (cols.size() >= 3 && !cols[0].empty() && !cols[1].empty()) {
                    int pref = _wtoi(cols[2].c_str());
                    if (pref != 0) {
                        _candPrefs[cols[0]][cols[1]] = pref;
                    }
                }
            }
            p = (lineEnd < end) ? (lineEnd + 1) : end;
        }
    }

    void SaveCandPrefs() {
        std::wstring path = SettingsManager::GetCandPrefsPath();
        std::wstring outW = L"# Addy IME Candidate Priority Preferences (reading\\tsurface\\tpref: 1=PinTop, -1=Demote, -2=Hide)\n";
        for (const auto& kv : _candPrefs) {
            for (const auto& sv : kv.second) {
                if (sv.second == 0) continue;
                outW += kv.first + L"\t" + sv.first + L"\t" + std::to_wstring(sv.second) + L"\n";
            }
        }
        std::string utf8 = SettingsManager::WideToUtf8(outW);
        HANDLE hFile = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hFile != INVALID_HANDLE_VALUE) {
            DWORD written = 0;
            WriteFile(hFile, utf8.c_str(), (DWORD)utf8.size(), &written, nullptr);
            CloseHandle(hFile);
            WIN32_FILE_ATTRIBUTE_DATA fad = {};
            if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad)) {
                _lastPrefWrite = fad.ftLastWriteTime;
            }
        }
    }

    static std::wstring ToLower(const std::wstring& s) {
        std::wstring out;
        out.reserve(s.size());
        for (wchar_t c : s) {
            if (c >= L'A' && c <= L'Z') out += (wchar_t)(c - L'A' + L'a');
            else out += c;
        }
        return out;
    }

    void OpenMappedDicts(HINSTANCE hInst) {
        std::vector<std::wstring> dirs;
        if (hInst) {
            wchar_t dllPath[MAX_PATH] = {};
            if (GetModuleFileNameW(hInst, dllPath, MAX_PATH) > 0) {
                std::wstring p(dllPath);
                size_t pos = p.find_last_of(L"\\/");
                if (pos != std::wstring::npos) dirs.push_back(p.substr(0, pos + 1));
            }
        }
        wchar_t pf[MAX_PATH] = {};
        if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PROGRAM_FILES, nullptr, 0, pf))) {
            dirs.push_back(std::wstring(pf) + L"\\Addy IME\\");
        }
        for (const auto& dir : dirs) {
            if (OpenDirectory(dir)) return;
        }
        // Fallback to TSV if binary not present
        if (!_mappedJp.IsOpen()) LoadSystemDict(hInst);
        if (!_mappedEn.IsOpen()) LoadEnglishDict(hInst);
    }

    void LoadSystemDict(HINSTANCE hInst) {
        _systemDictLoaded = true;
        std::vector<std::wstring> paths;
        if (hInst) {
            wchar_t dllPath[MAX_PATH] = {};
            if (GetModuleFileNameW(hInst, dllPath, MAX_PATH) > 0) {
                std::wstring p(dllPath);
                size_t pos = p.find_last_of(L"\\/");
                if (pos != std::wstring::npos) {
                    paths.push_back(p.substr(0, pos + 1) + L"system_dict.tsv");
                }
            }
        }
        wchar_t pf[MAX_PATH] = {};
        if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PROGRAM_FILES, nullptr, 0, pf))) {
            paths.push_back(std::wstring(pf) + L"\\Addy IME\\system_dict.tsv");
        }
        for (const auto& path : paths) {
            if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) {
                LoadTsvDictFile(path, _systemDict, false);
                return;
            }
        }
    }

    void LoadEnglishDict(HINSTANCE hInst) {
        std::vector<std::wstring> paths;
        if (hInst) {
            wchar_t dllPath[MAX_PATH] = {};
            if (GetModuleFileNameW(hInst, dllPath, MAX_PATH) > 0) {
                std::wstring p(dllPath);
                size_t pos = p.find_last_of(L"\\/");
                if (pos != std::wstring::npos) {
                    paths.push_back(p.substr(0, pos + 1) + L"english_dict.tsv");
                }
            }
        }
        wchar_t pf[MAX_PATH] = {};
        if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PROGRAM_FILES, nullptr, 0, pf))) {
            paths.push_back(std::wstring(pf) + L"\\Addy IME\\english_dict.tsv");
        }
        for (const auto& path : paths) {
            if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) {
                LoadEnglishFile(path);
                return;
            }
        }
    }

    void LoadEnglishFile(const std::wstring& path) {
        HANDLE hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hFile == INVALID_HANDLE_VALUE) return;
        DWORD size = GetFileSize(hFile, nullptr);
        if (size == INVALID_FILE_SIZE || size > 64 * 1024 * 1024) { CloseHandle(hFile); return; }
        std::string utf8(size, '\0');
        DWORD readBytes = 0;
        ReadFile(hFile, &utf8[0], size, &readBytes, nullptr);
        CloseHandle(hFile);

        _englishWords.reserve(400000);
        std::wstring content = SettingsManager::Utf8ToWide(utf8);
        const wchar_t* p = content.c_str();
        const wchar_t* end = p + content.size();
        while (p < end) {
            const wchar_t* lineEnd = p;
            while (lineEnd < end && *lineEnd != L'\n') ++lineEnd;
            const wchar_t* trimEnd = lineEnd;
            if (trimEnd > p && *(trimEnd - 1) == L'\r') --trimEnd;
            if (trimEnd > p && *p != L'#') {
                _englishWords.insert(ToLower(std::wstring(p, trimEnd - p)));
            }
            p = (lineEnd < end) ? (lineEnd + 1) : end;
        }
    }

    static bool LoadTsvDictFile(
        const std::wstring& path,
        std::unordered_map<std::wstring, std::vector<CandidateItem>>& target,
        bool isUser) {

        HANDLE hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hFile == INVALID_HANDLE_VALUE) return false;
        DWORD size = GetFileSize(hFile, nullptr);
        if (size == INVALID_FILE_SIZE || size > 64 * 1024 * 1024) { CloseHandle(hFile); return false; }
        std::string utf8(size, '\0');
        DWORD readBytes = 0;
        ReadFile(hFile, &utf8[0], size, &readBytes, nullptr);
        CloseHandle(hFile);

        if (utf8.size() >= 3 && (unsigned char)utf8[0] == 0xEF && (unsigned char)utf8[1] == 0xBB && (unsigned char)utf8[2] == 0xBF) {
            utf8.erase(0, 3);
        }

        if (isUser) target.clear();
        else target.reserve(300000);

        std::wstring content = SettingsManager::Utf8ToWide(utf8);
        const wchar_t* p = content.c_str();
        const wchar_t* end = p + content.size();

        while (p < end) {
            const wchar_t* lineEnd = p;
            while (lineEnd < end && *lineEnd != L'\n') ++lineEnd;
            const wchar_t* trimEnd = lineEnd;
            if (trimEnd > p && *(trimEnd - 1) == L'\r') --trimEnd;

            if (trimEnd > p && *p != L'#') {
                const wchar_t* t1 = p;
                while (t1 < trimEnd && *t1 != L'\t') ++t1;
                if (t1 < trimEnd) {
                    const wchar_t* col2Start = t1 + 1;
                    const wchar_t* t2 = col2Start;
                    while (t2 < trimEnd && *t2 != L'\t') ++t2;

                    if (t1 > p && t2 > col2Start) {
                        std::wstring reading(p, t1 - p);
                        std::wstring surface(col2Start, t2 - col2Start);
                        std::wstring ann;
                        if (t2 < trimEnd) {
                            const wchar_t* col3Start = t2 + 1;
                            const wchar_t* t3 = col3Start;
                            while (t3 < trimEnd && *t3 != L'\t') ++t3;
                            if (t3 > col3Start) ann.assign(col3Start, t3 - col3Start);
                        }
                        if (ann.empty() && isUser) ann = L"ユーザー辞書";
                        target[std::move(reading)].push_back({ std::move(surface), std::move(ann), isUser, false });
                    }
                }
            }
            p = (lineEnd < end) ? (lineEnd + 1) : end;
        }
        return true;
    }

    void ReloadUserDictIfChanged() {
        ULONGLONG nowTick = GetTickCount64();
        if (_lastUserCheckTick != 0 && (nowTick - _lastUserCheckTick) < 500) return;
        _lastUserCheckTick = nowTick;

        std::wstring path = SettingsManager::GetUserDictPath();
        WIN32_FILE_ATTRIBUTE_DATA fad = {};
        if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad)) {
            if (ProfileFileMissing() &&
                (_lastDictWrite.dwLowDateTime || _lastDictWrite.dwHighDateTime)) {
                _lastDictWrite = {};
                ClearUserWords();
            }
            return;
        }
        if (fad.ftLastWriteTime.dwLowDateTime == _lastDictWrite.dwLowDateTime &&
            fad.ftLastWriteTime.dwHighDateTime == _lastDictWrite.dwHighDateTime) return;
        if (LoadUserDictFile(path)) _lastDictWrite = fad.ftLastWriteTime;
    }

    void ClearUserWords() {
        _userDict.clear();
        _userKeyDict.clear();
        _rankSentence.reset();
        _left = LeftKnown{};
        _spellings.clear();
        _split.raw.clear();
        _mixed.kind = -1;
    }

    bool LoadUserDictFile(const std::wstring& path) {
        std::string utf8;
        if (!ReadProfileFile(path,utf8,16*1024*1024)) return false;

        if (utf8.size() >= 3 && (unsigned char)utf8[0] == 0xEF && (unsigned char)utf8[1] == 0xBB && (unsigned char)utf8[2] == 0xBF) {
            utf8.erase(0, 3);
        }

        ClearUserWords();
        std::wstring content = SettingsManager::Utf8ToWide(utf8);
        const wchar_t* p = content.c_str();
        const wchar_t* end = p + content.size();

        while (p < end) {
            const wchar_t* lineEnd = p;
            while (lineEnd < end && *lineEnd != L'\n') ++lineEnd;
            const wchar_t* trimEnd = lineEnd;
            if (trimEnd > p && *(trimEnd - 1) == L'\r') --trimEnd;

            if (trimEnd > p && *p != L'#') {
                // Split up to 5 columns: reading \t surface \t pos \t memo \t inputKey
                std::vector<std::wstring> cols;
                const wchar_t* cur = p;
                while (cur <= trimEnd) {
                    const wchar_t* tab = cur;
                    while (tab < trimEnd && *tab != L'\t') ++tab;
                    cols.emplace_back(cur, tab - cur);
                    if (tab == trimEnd) break;
                    cur = tab + 1;
                }
                if (cols.size() >= 2 && !cols[1].empty()) {
                    const std::wstring& reading = cols[0];
                    const std::wstring& surface = cols[1];
                    std::wstring ann = (cols.size() >= 3 && !cols[2].empty()) ? cols[2] : L"ユーザー辞書";
                    std::wstring inputKey = (cols.size() >= 5) ? cols[4] : L"";

                    if (!reading.empty()) {
                        NoteDynKeyLen(reading.size());
                        _userDict[reading].push_back({ surface, ann, true, false, false, false });
                    }
                    if (!inputKey.empty()) {
                        std::wstring keyAnn = (cols.size() >= 3 && !cols[2].empty()) ? cols[2] : L"キー登録";
                        _userKeyDict[ToLower(inputKey)].push_back({ surface, keyAnn, true, false, false, false });
                    }
                }
            }
            p = (lineEnd < end) ? (lineEnd + 1) : end;
        }
        return true;
    }

    void InitMsIme() {
        if (_feLangAttempted) return;
        _feLangAttempted = true;
        CLSID clsid = {};
        if (FAILED(CLSIDFromProgID(L"MSIME.Japan", &clsid))) return;
        IAddyFELanguage* lang = nullptr;
        if (SUCCEEDED(CoCreateInstance(clsid, nullptr, CLSCTX_INPROC_SERVER, ADDY_IID_IFELanguage, (void**)&lang)) && lang) {
            if (SUCCEEDED(lang->Open())) _feLang = lang;
            else lang->Release();
        }
    }

    template<typename Fn>
    void QueryMsIme(const std::wstring& reading, Fn&& addCand) {
        if (reading.empty()) return;

        // Fast 256-entry cache for MS-IME results (turns 35ms COM call into <0.01ms!)
        auto cit = _msImeCache.find(reading);
        if (cit != _msImeCache.end()) {
            for (const auto& t : cit->second) addCand(t, L"");
            return;
        }

        InitMsIme();
        if (!_feLang) return;

        std::vector<std::wstring> results;
        auto pushUnique = [&](const std::wstring& s) {
            if (s.empty()) return;
            for (const auto& ex : results) if (ex == s) return;
            results.push_back(s);
        };

        ADDY_MORRSLT* pRes = nullptr;
        HRESULT hr = _feLang->GetJMorphResult(
            FELANG_REQ_CONV,
            FELANG_CMODE_PHRASEPREDICT | FELANG_CMODE_BESTFIRST | FELANG_CMODE_MERGECAND,
            (INT)reading.size(), reading.c_str(), nullptr, &pRes);
        if (SUCCEEDED(hr) && pRes) {
            if (pRes->pwchOutput && pRes->cchOutput > 0) {
                pushUnique(std::wstring(pRes->pwchOutput, pRes->cchOutput));
            }
            CoTaskMemFree(pRes);
        }

        // Only make secondary COM call if primary call returned nothing (avoids 3x COM overhead!)
        if (results.empty()) {
            BSTR bIn = SysAllocStringLen(reading.c_str(), (UINT)reading.size());
            if (bIn) {
                BSTR bOut = nullptr;
                if (SUCCEEDED(_feLang->GetConversion(bIn, 1, -1, &bOut)) && bOut) {
                    pushUnique(std::wstring(bOut, SysStringLen(bOut)));
                    SysFreeString(bOut);
                }
                SysFreeString(bIn);
            }
        }

        if (_msImeCache.size() >= 256) {
            _msImeCache.clear();
        }
        _msImeCache[reading] = results;
        for (const auto& t : results) addCand(t, L"");
    }

    void InitFallbackBuiltInDict() {
        // Minimal fallback if system_dict.tsv is missing
        _systemDict[L"あでぃ"] = { { L"Addy IME", L"", false, false } };
        _systemDict[L"にほんご"] = { { L"日本語", L"", false, false } };
    }

    void InitEnglishDict() {
        static const wchar_t* kWords[] = {
            // Everyday & General English (600+ words)
            L"hello", L"world", L"yes", L"no", L"ok", L"okay", L"thank", L"thanks", L"sorry", L"please",
            L"good", L"great", L"nice", L"best", L"better", L"bad", L"new", L"old", L"open", L"close",
            L"save", L"load", L"start", L"stop", L"run", L"exit", L"quit", L"help", L"home", L"back",
            L"next", L"prev", L"previous", L"first", L"last", L"add", L"edit", L"delete", L"remove", L"create",
            L"make", L"copy", L"paste", L"cut", L"undo", L"redo", L"find", L"search", L"view", L"show",
            L"hide", L"list", L"menu", L"item", L"page", L"text", L"word", L"words", L"line", L"lines",
            L"name", L"type", L"mode", L"dark", L"light", L"auto", L"theme", L"color", L"black", L"white",
            L"blue", L"green", L"red", L"yellow", L"orange", L"purple", L"pink", L"gray", L"grey", L"size",
            L"width", L"height", L"top", L"left", L"right", L"bottom", L"center", L"middle", L"time", L"date",
            L"day", L"week", L"month", L"year", L"today", L"tomorrow", L"yesterday", L"now", L"later", L"soon",
            L"check", L"test", L"tests", L"pass", L"fail", L"fix", L"bug", L"bugs", L"error", L"errors",
            L"warn", L"warning", L"info", L"debug", L"log", L"logs", L"note", L"notes", L"memo", L"todo",
            L"done", L"ready", L"wait", L"true", L"false", L"null", L"none", L"all", L"any", L"some",
            L"more", L"less", L"high", L"low", L"fast", L"slow", L"easy", L"hard", L"simple", L"smart",
            L"free", L"pro", L"dev", L"beta", L"alpha", L"stable", L"latest", L"final", L"draft", L"sample",
            L"example", L"demo", L"guide", L"manual", L"docs", L"readme", L"license", L"about", L"contact", L"support",
            L"share", L"send", L"receive", L"reply", L"forward", L"upload", L"download", L"sync", L"backup", L"restore",
            L"import", L"export", L"print", L"scan", L"zoom", L"focus", L"blur", L"hover", L"active", L"enable",
            L"disable", L"enabled", L"disabled", L"allow", L"deny", L"block", L"accept", L"reject", L"cancel", L"confirm",
            L"apply", L"reset", L"clear", L"refresh", L"reload", L"retry", L"skip", L"continue", L"finish", L"complete",
            L"success", L"failed", L"pending", L"running", L"paused", L"stopped", L"online", L"offline", L"public", L"private",
            L"shared", L"personal", L"work", L"team", L"group", L"member", L"owner", L"manager", L"leader", L"client",
            L"customer", L"partner", L"vendor", L"company", L"office", L"project", L"task", L"tasks", L"issue", L"issues",
            L"ticket", L"plan", L"goal", L"roadmap", L"sprint", L"review", L"report", L"summary", L"detail", L"details",
            L"status", L"progress", L"result", L"results", L"score", L"rank", L"rate", L"count", L"total", L"average",
            L"min", L"max", L"limit", L"range", L"scale", L"level", L"grade", L"point", L"points", L"step",
            L"steps", L"stage", L"phase", L"order", L"sort", L"filter", L"query", L"match", L"exact", L"fuzzy",
            L"prefix", L"suffix", L"index", L"table", L"row", L"rows", L"column", L"columns", L"cell", L"field",
            L"value", L"values", L"label", L"title", L"header", L"footer", L"sidebar", L"navbar", L"toolbar", L"banner",
            L"card", L"badge", L"chip", L"tag", L"tags", L"link", L"links", L"image", L"images", L"photo",
            L"video", L"audio", L"music", L"sound", L"voice", L"movie", L"stream", L"live", L"play", L"pause",
            L"record", L"volume", L"mute", L"screen", L"display", L"monitor", L"camera", L"mic", L"speaker", L"battery",
            L"power", L"sleep", L"wake", L"lock", L"unlock", L"login", L"logout", L"signin", L"signup", L"register",
            L"account", L"profile", L"avatar", L"email", L"mail", L"inbox", L"chat", L"message", L"comment", L"post",
            L"like", L"follow", L"friend", L"notify", L"alert", L"popup", L"toast", L"modal", L"dialog", L"window",
            L"panel", L"frame", L"border", L"margin", L"padding", L"shadow", L"radius", L"grid", L"flex", L"layout",
            L"style", L"styles", L"design", L"brand", L"logo", L"icon", L"icons", L"font", L"fonts", L"emoji",
            L"symbol", L"symbols", L"arrow", L"star", L"heart", L"check", L"cross", L"plus", L"minus", L"equal",

            // Tech, OS, Programming & Services
            L"addy", L"ime", L"app", L"apps", L"soft", L"software", L"hardware", L"device", L"tool", L"tools",
            L"code", L"coding", L"coder", L"script", L"build", L"builder", L"clean", L"setup", L"install", L"installer",
            L"uninstall", L"update", L"upgrade", L"patch", L"release", L"version", L"config", L"setting", L"settings", L"option",
            L"options", L"default", L"custom", L"preset", L"user", L"users", L"admin", L"guest", L"root", L"sudo",
            L"password", L"passwd", L"secret", L"token", L"oauth", L"jwt", L"auth", L"key", L"keys", L"shortcut",
            L"hotkey", L"enter", L"return", L"shift", L"ctrl", L"alt", L"space", L"tab", L"esc", L"escape",
            L"backspace", L"insert", L"click", L"press", L"scroll", L"drag", L"drop", L"input", L"output", L"stdin",
            L"stdout", L"stderr", L"read", L"write", L"append", L"file", L"files", L"folder", L"folders", L"path",
            L"dir", L"directory", L"disk", L"drive", L"mount", L"cloud", L"local", L"remote", L"host", L"hostname",
            L"domain", L"port", L"http", L"https", L"www", L"url", L"uri", L"web", L"site", L"website",
            L"browser", L"cookie", L"session", L"cache", L"proxy", L"gateway", L"router", L"switch", L"modem", L"network",
            L"internet", L"wifi", L"lan", L"wan", L"vpn", L"dns", L"dhcp", L"ip", L"ipv4", L"ipv6",
            L"tcp", L"udp", L"ssh", L"ftp", L"sftp", L"ssl", L"tls", L"cert", L"ping", L"curl",
            L"wget", L"api", L"rest", L"graphql", L"grpc", L"webhook", L"socket", L"sdk", L"cli", L"gui",
            L"tui", L"ui", L"ux", L"os", L"pc", L"cpu", L"gpu", L"npu", L"ram", L"rom",
            L"ssd", L"hdd", L"nvme", L"usb", L"hdmi", L"bios", L"uefi", L"kernel", L"driver", L"service",
            L"daemon", L"process", L"thread", L"async", L"await", L"sync", L"mutex", L"event", L"signal", L"pipe",
            L"html", L"css", L"scss", L"sass", L"less", L"js", L"ts", L"jsx", L"tsx", L"wasm",
            L"json", L"xml", L"yaml", L"yml", L"toml", L"ini", L"env", L"csv", L"tsv", L"sql",
            L"nosql", L"db", L"mysql", L"postgres", L"sqlite", L"redis", L"mongo", L"pdf", L"png", L"jpg",
            L"jpeg", L"gif", L"svg", L"webp", L"ico", L"bmp", L"mp3", L"mp4", L"wav", L"mkv",
            L"avi", L"mov", L"zip", L"tar", L"gz", L"rar", L"exe", L"dll", L"lib", L"msi",
            L"iso", L"dmg", L"apk", L"ipa", L"deb", L"rpm", L"md", L"txt", L"log", L"doc",
            L"docx", L"xls", L"xlsx", L"ppt", L"pptx", L"git", L"github", L"gitlab", L"bitbucket", L"commit",
            L"push", L"pull", L"fetch", L"merge", L"rebase", L"branch", L"checkout", L"clone", L"fork", L"stash",
            L"diff", L"blame", L"npm", L"npx", L"yarn", L"pnpm", L"node", L"nodejs", L"deno", L"bun",
            L"react", L"vue", L"nuxt", L"next", L"nextjs", L"svelte", L"angular", L"astro", L"vite", L"webpack",
            L"tailwind", L"bootstrap", L"python", L"pip", L"venv", L"conda", L"django", L"flask", L"fastapi", L"pandas",
            L"numpy", L"pytorch", L"rust", L"cargo", L"crate", L"go", L"golang", L"java", L"maven", L"gradle",
            L"spring", L"kotlin", L"swift", L"xcode", L"dart", L"flutter", L"dotnet", L"csharp", L"wpf", L"winui",
            L"cpp", L"cmake", L"make", L"ninja", L"clang", L"gcc", L"mingw", L"llvm", L"msvc", L"msbuild",
            L"docker", L"compose", L"k8s", L"helm", L"terraform", L"ansible", L"aws", L"gcp", L"azure", L"vercel",
            L"netlify", L"cloudflare", L"firebase", L"supabase", L"heroku", L"linux", L"ubuntu", L"debian", L"fedora", L"arch",
            L"windows", L"win", L"powershell", L"bash", L"zsh", L"fish", L"cmd", L"wsl", L"macos", L"mac",
            L"android", L"ios", L"ipados", L"iphone", L"ipad", L"macbook", L"pixel", L"surface", L"chrome", L"edge",
            L"firefox", L"safari", L"brave", L"opera", L"google", L"apple", L"microsoft", L"amazon", L"meta", L"nvidia",
            L"amd", L"intel", L"openai", L"anthropic", L"gemini", L"claude", L"chatgpt", L"copilot", L"youtube", L"twitter",
            L"discord", L"slack", L"notion", L"obsidian", L"figma", L"canva", L"adobe", L"photoshop", L"excel", L"word",
            L"powerpoint", L"outlook", L"teams", L"zoom", L"meet", L"drive", L"gmail", L"calendar", L"maps", L"vscode",
            L"cursor", L"vim", L"neovim", L"emacs", L"server", L"client", L"backend", L"frontend", L"fullstack", L"mobile",
            L"desktop", L"native", L"hybrid", L"plugin", L"addon", L"extension", L"module", L"package", L"library", L"framework",
            L"engine", L"runtime", L"compiler", L"linker", L"parser", L"lexer", L"ast", L"queue", L"stack", L"heap",
            L"tree", L"graph", L"hash", L"map", L"set", L"vector", L"array", L"slice", L"buffer", L"stream",
            L"class", L"struct", L"enum", L"union", L"trait", L"interface", L"func", L"function", L"method", L"lambda",
            L"closure", L"const", L"static", L"final", L"virtual", L"override", L"public", L"private", L"protected", L"internal",
            L"import", L"export", L"from", L"as", L"try", L"catch", L"throw", L"finally", L"switch", L"case",
            L"break", L"continue", L"while", L"for", L"foreach", L"if", L"else", L"string", L"int", L"uint",
            L"long", L"float", L"double", L"bool", L"char", L"byte", L"void", L"var", L"let", L"auto",
            L"model", L"data", L"state", L"store", L"action", L"reducer", L"hook", L"context", L"props", L"component",
            // Additional 200+ common English & tech words for v0.4.0 (total 3000+ words with system_dict!)
            L"about", L"above", L"access", L"across", L"actual", L"adapter", L"address", L"adjust", L"advance", L"advice",
            L"after", L"again", L"against", L"agent", L"agree", L"ahead", L"album", L"align", L"alive", L"almost",
            L"alone", L"along", L"already", L"always", L"amount", L"anchor", L"angle", L"animal", L"animate", L"annual",
            L"answer", L"anyone", L"anything", L"appear", L"apply", L"archive", L"area", L"argue", L"around", L"arrive",
            L"article", L"artist", L"aspect", L"assert", L"asset", L"assign", L"assist", L"assume", L"attach", L"attack",
            L"attempt", L"attend", L"author", L"autumn", L"avail", L"avoid", L"award", L"aware", L"awesome", L"balance",
            L"basic", L"batch", L"beach", L"beauty", L"become", L"before", L"begin", L"behave", L"behind", L"believe",
            L"belong", L"below", L"bench", L"benefit", L"beside", L"between", L"beyond", L"binary", L"binding", L"bitmap",
            L"blank", L"blend", L"blink", L"board", L"bonus", L"boost", L"bottom", L"bounce", L"bound", L"box",
            L"brain", L"brave", L"bread", L"bridge", L"brief", L"bright", L"bring", L"broad", L"broker", L"brush",
            L"bubble", L"bucket", L"budget", L"bundle", L"burger", L"burst", L"button", L"buyer", L"bypass", L"cabin",
            L"cable", L"calc", L"caller", L"canvas", L"cap", L"caption", L"capture", L"carbon", L"career", L"careful",
            L"carpet", L"carry", L"catalog", L"cause", L"center", L"central", L"chain", L"chair", L"chance", L"change",
            L"channel", L"chapter", L"charge", L"chart", L"cheap", L"cheat", L"cherry", L"chest", L"chief", L"child",
            L"choice", L"choose", L"chrome", L"chunk", L"circle", L"citizen", L"city", L"claim", L"classic", L"clause",
            L"clever", L"climate", L"climb", L"clock", L"cluster", L"coach", L"coast", L"coffee", L"coin", L"collect",
            L"college", L"column", L"combat", L"combine", L"comedy", L"comfort", L"command", L"common", L"compact", L"compare",
            L"compass", L"compete", L"compile", L"complex", L"compute", L"concept", L"concern", L"concert", L"conduct", L"connect",
            L"console", L"consume", L"contain", L"content", L"contest", L"control", L"convert", L"cookie", L"cooling", L"copper",
            L"corner", L"correct", L"cost", L"cotton", L"couch", L"council", L"counter", L"country", L"couple", L"course",
            L"court", L"cover", L"craft", L"crash", L"crazy", L"cream", L"credit", L"crew", L"crisis", L"critic",
            L"crop", L"crowd", L"crown", L"crucial", L"cruise", L"crystal", L"culture", L"curious", L"current", L"cursor",
            L"curtain", L"curve", L"cushion", L"cycle", L"daily", L"damage", L"dance", L"danger", L"dash", L"dealer",
            L"debate", L"decade", L"decide", L"decimal", L"deck", L"declare", L"decode", L"decrypt", L"deep", L"defeat",
            L"defend", L"define", L"degree", L"delay", L"deliver", L"demand", L"density", L"depend", L"deploy", L"deposit",
            L"depth", L"derive", L"descend", L"desert", L"deserve", L"desk", L"destroy", L"detect", L"develop", L"diagram",
            L"dial", L"diamond", L"diary", L"dict", L"diesel", L"diet", L"differ", L"digest", L"digital", L"dignity",
            L"dinner", L"direct", L"dirt", L"disc", L"discuss", L"disease", L"dish", L"dismiss", L"dispose", L"dispute",
            L"distant", L"distinct", L"diverse", L"divide", L"doctor", L"document", L"dollar", L"dolphin", L"donate", L"double",
            L"doubt", L"dozen", L"dragon", L"drama", L"drawer", L"dream", L"dress", L"drift", L"drill", L"drink",
            L"driver", L"drought", L"drum", L"during", L"dust", L"duty", L"dynamic", L"eager", L"eagle", L"early"
        };
        for (const wchar_t* w : kWords) {
            _englishWords.insert(w);
        }
    }
};
