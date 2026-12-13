#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <algorithm>
#include "Settings.h"

// Minimal IFELanguage COM definitions (works on any Windows without msime.h)
#ifndef FELANG_REQ_CONV
#define FELANG_REQ_CONV      0x00010000
#define FELANG_REQ_RECONV    0x00020000
#define FELANG_CMODE_MONORUBY       0x00000002
#define FELANG_CMODE_NOPRUNING      0x00000004
#define FELANG_CMODE_KATAKANAOUT    0x00000008
#define FELANG_CMODE_HIRAGANAOUT    0x00000000
#define FELANG_CMODE_HALFWIDTHOUT   0x00000010
#define FELANG_CMODE_FULLWIDTHOUT   0x00000020
#define FELANG_CMODE_BOPOMOFO       0x00000040
#define FELANG_CMODE_HANGUL         0x00000080
#define FELANG_CMODE_PINYIN         0x00000100
#define FELANG_CMODE_PRECONV        0x00000200
#define FELANG_CMODE_RADICAL        0x00000400
#define FELANG_CMODE_UNKNOWNREADING 0x00000800
#define FELANG_CMODE_MERGECAND      0x00001000
#define FELANG_CMODE_ROMAN          0x00002000
#define FELANG_CMODE_BESTFIRST      0x00004000
#define FELANG_CMODE_USENOREVWORDS  0x00008000
#define FELANG_CMODE_NONE           0x01000000
#define FELANG_CMODE_PLAURALCLAUSE  0x02000000
#define FELANG_CMODE_SINGLECONVERT  0x04000000
#define FELANG_CMODE_AUTOMATIC      0x08000000
#define FELANG_CMODE_PHRASEPREDICT  0x10000000
#define FELANG_CMODE_CONVERSATION   0x20000000
#define FELANG_CMODE_NOINVISIBLECHAR 0x40000000
#endif

#pragma pack(push, 1)
struct ADDY_WDD {
    WORD wDispPos;
    union {
        WORD wReadPos;
        WORD wCompPos;
    };
    WORD cchDisp;
    union {
        WORD cchRead;
        WORD cchComp;
    };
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
    union {
        WCHAR* pwchRead;
        WCHAR* pwchComp;
    };
    union {
        WORD cchRead;
        WORD cchComp;
    };
    WORD* pchInputPos;
    WORD* pchOutputIdxWDD;
    union {
        WORD* pchReadIdxWDD;
        WORD* pchCompIdxWDD;
    };
    WORD* paMonoRubyPos;
    ADDY_WDD* pWDD;
    INT cWDD;
    VOID* pPrivate;
    WCHAR BLKBuff[1];
};
#pragma pack(pop)

// IID_IFELanguage = {019F7152-E6DB-11D0-83C3-00C04FDDB82E}
static const IID ADDY_IID_IFELanguage = {
    0x019f7152, 0xe6db, 0x11d0, { 0x83, 0xc3, 0x00, 0xc0, 0x4f, 0xdd, 0xb8, 0x2e }
};

struct IAddyFELanguage : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Open() = 0;
    virtual HRESULT STDMETHODCALLTYPE Close() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetJMorphResult(
        DWORD dwRequest,
        DWORD dwCMode,
        INT cwchInput,
        const WCHAR* pwchInput,
        DWORD* pfCInfo,
        ADDY_MORRSLT** ppResult) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetConversionModeCaps(DWORD* pdwCaps) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPhonetic(
        BSTR string,
        LONG start,
        LONG length,
        BSTR* phonetic) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetConversion(
        BSTR string,
        LONG start,
        LONG length,
        BSTR* result) = 0;
};

struct CandidateItem {
    std::wstring text;
    std::wstring annotation;
    bool isUserWord = false;
};

class RomajiConverter {
public:
    RomajiConverter() {
        InitTable();
    }

    // Feed a single ASCII char (lowercase) into romaji buffer; appends produced kana to outKana
    void Feed(wchar_t ch, std::wstring& romajiBuf, std::wstring& outKana) const {
        if (ch >= L'A' && ch <= L'Z') {
            ch = (wchar_t)(ch - L'A' + L'a');
        }

        // Punctuation immediate conversion
        if (ch == L'-') { FlushPendingN(romajiBuf, outKana); outKana += L"ー"; return; }
        if (ch == L'.') { FlushPendingN(romajiBuf, outKana); outKana += L"。"; return; }
        if (ch == L',') { FlushPendingN(romajiBuf, outKana); outKana += L"、"; return; }
        if (ch == L'[') { FlushPendingN(romajiBuf, outKana); outKana += L"「"; return; }
        if (ch == L']') { FlushPendingN(romajiBuf, outKana); outKana += L"」"; return; }
        if (ch == L'/') { FlushPendingN(romajiBuf, outKana); outKana += L"・"; return; }
        if (ch == L'!') { FlushPendingN(romajiBuf, outKana); outKana += L"！"; return; }
        if (ch == L'?') { FlushPendingN(romajiBuf, outKana); outKana += L"？"; return; }

        if (ch < L'a' || ch > L'z') {
            FlushPendingN(romajiBuf, outKana);
            outKana += ch;
            return;
        }

        // Handle 'n' followed by non-vowel/non-y/non-n
        if (romajiBuf == L"n" && ch != L'a' && ch != L'i' && ch != L'u' && ch != L'e' && ch != L'o' && ch != L'y' && ch != L'n') {
            outKana += L"ん";
            romajiBuf.clear();
        }

        // Handle sokuon (double consonant like kk, tt, ss, pp, etc., except nn)
        if (romajiBuf.size() == 1 && romajiBuf[0] == ch && ch != L'a' && ch != L'i' && ch != L'u' && ch != L'e' && ch != L'o' && ch != L'n') {
            outKana += L"っ";
            return; // keep single ch in romajiBuf
        }

        romajiBuf += ch;

        // Exact match check
        auto it = _table.find(romajiBuf);
        if (it != _table.end()) {
            outKana += it->second;
            romajiBuf.clear();
            return;
        }

        // Check if romajiBuf is a valid prefix of any entry
        if (IsPrefix(romajiBuf)) {
            return;
        }

        // If not a valid prefix, emit leading chars or retry from last char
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
        } else if (!romajiBuf.empty()) {
            outKana += romajiBuf;
            romajiBuf.clear();
        }
    }

    static std::wstring HiraganaToKatakana(const std::wstring& s) {
        std::wstring out;
        out.reserve(s.size());
        for (wchar_t c : s) {
            if (c >= 0x3041 && c <= 0x3096) {
                out += (wchar_t)(c + 0x60);
            } else {
                out += c;
            }
        }
        return out;
    }

    static std::wstring ToHalfWidthKatakana(const std::wstring& s) {
        // Simple fallback: return katakana
        return HiraganaToKatakana(s);
    }

private:
    std::unordered_map<std::wstring, std::wstring> _table;
    std::unordered_set<std::wstring> _prefixes;

    void Add(const wchar_t* r, const wchar_t* k) {
        std::wstring rs(r);
        _table[rs] = k;
        for (size_t i = 1; i < rs.size(); ++i) {
            _prefixes.insert(rs.substr(0, i));
        }
    }

    bool IsPrefix(const std::wstring& s) const {
        return _prefixes.find(s) != _prefixes.end();
    }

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

        // Youon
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

        // Foreign / extended
        Add(L"fa", L"ふぁ"); Add(L"fi", L"ふぃ"); Add(L"fe", L"ふぇ"); Add(L"fo", L"ふぉ");
        Add(L"va", L"ゔぁ"); Add(L"vi", L"ゔぃ"); Add(L"vu", L"ゔ"); Add(L"ve", L"ゔぇ"); Add(L"vo", L"ゔぉ");
        Add(L"wi", L"うぃ"); Add(L"we", L"うぇ"); Add(L"wha", L"うぁ"); Add(L"whi", L"うぃ"); Add(L"whe", L"うぇ"); Add(L"who", L"うぉ");
        Add(L"thi", L"てぃ"); Add(L"dhi", L"でぃ"); Add(L"twu", L"とぅ"); Add(L"dwu", L"どぅ");

        // Small kana
        Add(L"xa", L"ぁ"); Add(L"xi", L"ぃ"); Add(L"xu", L"ぅ"); Add(L"xe", L"ぇ"); Add(L"xo", L"ぉ");
        Add(L"la", L"ぁ"); Add(L"li", L"ぃ"); Add(L"lu", L"ぅ"); Add(L"le", L"ぇ"); Add(L"lo", L"ぉ");
        Add(L"xya", L"ゃ"); Add(L"xyu", L"ゅ"); Add(L"xyo", L"ょ");
        Add(L"lya", L"ゃ"); Add(L"lyu", L"ゅ"); Add(L"lyo", L"ょ");
        Add(L"xtu", L"っ"); Add(L"xtsu", L"っ"); Add(L"ltu", L"っ"); Add(L"ltsu", L"っ");
        Add(L"xwa", L"ゎ"); Add(L"lwa", L"ゎ");
    }
};

class DictionaryEngine {
public:
    DictionaryEngine() {
        InitBuiltInDict();
    }

    ~DictionaryEngine() {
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

    void EnsureLoaded() {
        ReloadUserDictIfChanged();
    }

    std::vector<CandidateItem> Convert(const std::wstring& reading, bool useMsImeFallback, int maxCandidates) {
        ReloadUserDictIfChanged();
        std::vector<CandidateItem> result;
        std::unordered_set<std::wstring> seen;

        auto addCand = [&](const std::wstring& text, const std::wstring& ann, bool isUser) {
            if (text.empty()) return;
            if (seen.insert(text).second) {
                result.push_back({ text, ann, isUser });
            }
        };

        // 1. User Dictionary (HIGHEST PRIORITY! Newer entries first)
        auto uit = _userDict.find(reading);
        if (uit != _userDict.end()) {
            for (auto rit = uit->second.rbegin(); rit != uit->second.rend(); ++rit) {
                addCand(rit->text, rit->annotation, true);
            }
        }

        // 2. Windows MS-IME IFELanguage fallback (provides rich Japanese kanji conversion)
        if (useMsImeFallback && !reading.empty()) {
            QueryMsIme(reading, addCand);
        }

        // 3. Built-in basic dictionary
        auto bit = _builtIn.find(reading);
        if (bit != _builtIn.end()) {
            for (const auto& w : bit->second) {
                addCand(w, L"", false);
            }
        }

        // 4. Katakana & Hiragana fallbacks
        std::wstring kata = RomajiConverter::HiraganaToKatakana(reading);
        if (kata != reading) {
            addCand(kata, L"カタカナ", false);
        }
        addCand(reading, L"ひらがな", false);

        if ((int)result.size() > maxCandidates) {
            result.resize(maxCandidates);
        }
        return result;
    }

private:
    std::unordered_map<std::wstring, std::vector<CandidateItem>> _userDict;
    std::unordered_map<std::wstring, std::vector<std::wstring>> _builtIn;
    FILETIME _lastDictWrite = {};
    IAddyFELanguage* _feLang = nullptr;
    bool _feLangAttempted = false;

    void InitMsIme() {
        if (_feLangAttempted) return;
        _feLangAttempted = true;
        CLSID clsid = {};
        if (FAILED(CLSIDFromProgID(L"MSIME.Japan", &clsid))) {
            return;
        }
        IAddyFELanguage* lang = nullptr;
        if (SUCCEEDED(CoCreateInstance(clsid, nullptr, CLSCTX_INPROC_SERVER, ADDY_IID_IFELanguage, (void**)&lang)) && lang) {
            if (SUCCEEDED(lang->Open())) {
                _feLang = lang;
            } else {
                lang->Release();
            }
        }
    }

    template<typename Fn>
    void QueryMsIme(const std::wstring& reading, Fn&& addCand) {
        InitMsIme();
        if (!_feLang) return;

        // First: Best-first phrase conversion
        ADDY_MORRSLT* pRes = nullptr;
        HRESULT hr = _feLang->GetJMorphResult(
            FELANG_REQ_CONV,
            FELANG_CMODE_PHRASEPREDICT | FELANG_CMODE_BESTFIRST | FELANG_CMODE_MERGECAND,
            (INT)reading.size(),
            reading.c_str(),
            nullptr,
            &pRes);
        if (SUCCEEDED(hr) && pRes) {
            if (pRes->pwchOutput && pRes->cchOutput > 0) {
                addCand(std::wstring(pRes->pwchOutput, pRes->cchOutput), L"", false);
            }
            CoTaskMemFree(pRes);
        }

        // Second: Single conversion candidates
        pRes = nullptr;
        hr = _feLang->GetJMorphResult(
            FELANG_REQ_CONV,
            FELANG_CMODE_SINGLECONVERT | FELANG_CMODE_NOINVISIBLECHAR,
            (INT)reading.size(),
            reading.c_str(),
            nullptr,
            &pRes);
        if (SUCCEEDED(hr) && pRes) {
            if (pRes->pwchOutput && pRes->cchOutput > 0) {
                addCand(std::wstring(pRes->pwchOutput, pRes->cchOutput), L"", false);
            }
            CoTaskMemFree(pRes);
        }

        // Third: GetConversion BSTR fallback
        BSTR bIn = SysAllocStringLen(reading.c_str(), (UINT)reading.size());
        if (bIn) {
            BSTR bOut = nullptr;
            if (SUCCEEDED(_feLang->GetConversion(bIn, 1, -1, &bOut)) && bOut) {
                addCand(std::wstring(bOut, SysStringLen(bOut)), L"", false);
                SysFreeString(bOut);
            }
            SysFreeString(bIn);
        }
    }

    void ReloadUserDictIfChanged() {
        std::wstring path = SettingsManager::GetUserDictPath();
        WIN32_FILE_ATTRIBUTE_DATA fad = {};
        if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad)) {
            return;
        }
        if (fad.ftLastWriteTime.dwLowDateTime == _lastDictWrite.dwLowDateTime &&
            fad.ftLastWriteTime.dwHighDateTime == _lastDictWrite.dwHighDateTime) {
            return;
        }
        _lastDictWrite = fad.ftLastWriteTime;

        HANDLE hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hFile == INVALID_HANDLE_VALUE) return;
        DWORD size = GetFileSize(hFile, nullptr);
        if (size == INVALID_FILE_SIZE || size > 16 * 1024 * 1024) {
            CloseHandle(hFile);
            return;
        }
        std::string utf8(size, '\0');
        DWORD readBytes = 0;
        ReadFile(hFile, &utf8[0], size, &readBytes, nullptr);
        CloseHandle(hFile);

        // Strip UTF-8 BOM if present
        if (utf8.size() >= 3 && (unsigned char)utf8[0] == 0xEF && (unsigned char)utf8[1] == 0xBB && (unsigned char)utf8[2] == 0xBF) {
            utf8.erase(0, 3);
        }

        _userDict.clear();
        std::wstring content = SettingsManager::Utf8ToWide(utf8);
        std::wstringstream ss(content);
        std::wstring line;
        while (std::getline(ss, line)) {
            if (!line.empty() && line.back() == L'\r') line.pop_back();
            if (line.empty() || line[0] == L'#') continue;

            // Split by tab: reading \t surface \t pos \t memo
            std::vector<std::wstring> cols;
            size_t start = 0;
            while (true) {
                size_t tab = line.find(L'\t', start);
                if (tab == std::wstring::npos) {
                    cols.push_back(line.substr(start));
                    break;
                }
                cols.push_back(line.substr(start, tab - start));
                start = tab + 1;
            }
            if (cols.size() >= 2 && !cols[0].empty() && !cols[1].empty()) {
                std::wstring ann = L"ユーザー辞書";
                if (cols.size() >= 3 && !cols[2].empty()) {
                    ann = cols[2];
                }
                _userDict[cols[0]].push_back({ cols[1], ann, true });
            }
        }
    }

    void InitBuiltInDict() {
        _builtIn[L"あでぃ"] = { L"Addy IME", L"Addy" };
        _builtIn[L"にほんご"] = { L"日本語" };
        _builtIn[L"へんかん"] = { L"変換", L"返還" };
        _builtIn[L"ごへんかん"] = { L"誤変換" };
        _builtIn[L"ごく"] = { L"語句" };
        _builtIn[L"ついか"] = { L"追加" };
        _builtIn[L"せってい"] = { L"設定" };
        _builtIn[L"じしょ"] = { L"辞書" };
        _builtIn[L"こんにちは"] = { L"こんにちは", L"今日は" };
        _builtIn[L"ありがとう"] = { L"ありがとう", L"有難う" };
        _builtIn[L"よろしく"] = { L"よろしく", L"宜しく" };
        _builtIn[L"おねがいします"] = { L"お願いします", L"お願い致します" };
        _builtIn[L"きょう"] = { L"今日", L"京", L"強" };
        _builtIn[L"あした"] = { L"明日" };
        _builtIn[L"きのう"] = { L"昨日", L"機能" };
        _builtIn[L"かいはつ"] = { L"開発" };
        _builtIn[L"しよう"] = { L"仕様", L"使用", L"しよう" };
        _builtIn[L"たんご"] = { L"単語" };
        _builtIn[L"とうろく"] = { L"登録" };
    }
};
