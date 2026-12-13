#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <algorithm>
#include "Settings.h"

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
};

class RomajiConverter {
public:
    RomajiConverter() { InitTable(); }

    void Feed(wchar_t ch, std::wstring& romajiBuf, std::wstring& outKana) const {
        if (ch >= L'A' && ch <= L'Z') {
            ch = (wchar_t)(ch - L'A' + L'a');
        }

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
        } else if (!romajiBuf.empty()) {
            outKana += romajiBuf;
            romajiBuf.clear();
        }
    }

    // Recompute kana from full raw ASCII string (useful after backspace!)
    void RebuildFromRaw(const std::wstring& rawAscii, std::wstring& outKana, std::wstring& outRomajiBuf) const {
        outKana.clear();
        outRomajiBuf.clear();
        for (wchar_t c : rawAscii) {
            Feed(c, outRomajiBuf, outKana);
        }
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
        Add(L"va", L"ゔぁ"); Add(L"vi", L"ゔぃ"); Add(L"vu", L"ゔ"); Add(L"ve", L"ゔぇ"); Add(L"vo", L"ゔぉ");
        Add(L"wi", L"うぃ"); Add(L"we", L"うぇ"); Add(L"wha", L"うぁ"); Add(L"whi", L"うぃ"); Add(L"whe", L"うぇ"); Add(L"who", L"うぉ");
        Add(L"thi", L"てぃ"); Add(L"dhi", L"でぃ"); Add(L"twu", L"とぅ"); Add(L"dwu", L"どぅ");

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
        InitBuiltInJapaneseDict();
        InitEnglishDict();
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

    bool HasUserWord(const std::wstring& reading, const std::wstring& rawAscii) {
        ReloadUserDictIfChanged();
        if (!reading.empty() && _userDict.find(reading) != _userDict.end()) return true;
        if (!rawAscii.empty() && _userDict.find(rawAscii) != _userDict.end()) return true;
        return false;
    }

    bool IsLikelyEnglish(const std::wstring& rawAscii) const {
        if (rawAscii.empty()) return false;

        bool hasUpper = false;
        bool hasDigitOrUnderscore = false;
        std::wstring lower;
        lower.reserve(rawAscii.size());

        for (wchar_t c : rawAscii) {
            if (c >= L'A' && c <= L'Z') {
                hasUpper = true;
                lower += (wchar_t)(c - L'A' + L'a');
            } else {
                if ((c >= L'0' && c <= L'9') || c == L'_' || c == L'@' || c == L':') {
                    hasDigitOrUnderscore = true;
                }
                lower += c;
            }
        }

        // 1. Contains uppercase letter (e.g., Windows, Addy, API, GitHub, URL, OK)
        if (hasUpper) return true;

        // 2. Contains digit / underscore / @ / : (e.g., v0.2.0, mp4, user_id, https://)
        if (hasDigitOrUnderscore) return true;

        // 3. Exact match in built-in English vocabulary (260+ common words)
        if (_englishWords.find(lower) != _englishWords.end()) return true;

        // 4. Non-Japanese English letter/cluster patterns
        if (lower.find(L'q') != std::wstring::npos) return true;
        for (size_t i = 0; i < lower.size(); ++i) {
            if (lower[i] == L'c') {
                if (i + 1 < lower.size()) {
                    wchar_t nxt = lower[i + 1];
                    if (nxt != L'h' && nxt != L'y' && nxt != L'c') return true;
                }
            }
        }
        static const wchar_t* kEnglishClusters[] = {
            L"th", L"ph", L"gh", L"ck", L"wh", L"str", L"spr", L"scr",
            L"pl", L"pr", L"tr", L"dr", L"cr", L"br", L"fr", L"gr",
            L"bl", L"cl", L"fl", L"gl", L"sl", L"sp", L"st", L"sk", L"sw",
            L"tion", L"ment", L"ness", L"able", L"ing", L"ight", L"ould"
        };
        if (lower.size() >= 3) {
            for (const wchar_t* pat : kEnglishClusters) {
                if (lower.find(pat) != std::wstring::npos) return true;
            }
        }

        return false;
    }

    std::vector<CandidateItem> Convert(
        const std::wstring& reading,
        const std::wstring& rawAscii,
        bool useMsImeFallback,
        bool autoEnglishMix,
        int maxCandidates) {

        ReloadUserDictIfChanged();
        std::vector<CandidateItem> result;
        std::unordered_set<std::wstring> seen;

        auto addCand = [&](const std::wstring& text, const std::wstring& ann, bool isUser, bool isAutoEn = false) {
            if (text.empty()) return;
            if (seen.insert(text).second) {
                result.push_back({ text, ann, isUser, isAutoEn });
            }
        };

        // 1. User Dictionary (ALWAYS HIGHEST PRIORITY! Check both hiragana reading & rawAscii)
        auto checkUser = [&](const std::wstring& key) {
            if (key.empty()) return;
            auto uit = _userDict.find(key);
            if (uit != _userDict.end()) {
                for (auto rit = uit->second.rbegin(); rit != uit->second.rend(); ++rit) {
                    addCand(rit->text, rit->annotation, true, false);
                }
            }
        };
        checkUser(reading);
        if (rawAscii != reading) checkUser(rawAscii);

        // 2. Auto English-Japanese Mixed Input Detection
        bool isEn = autoEnglishMix && IsLikelyEnglish(rawAscii);
        if (isEn) {
            addCand(rawAscii, L"英語 (自動)", false, true);
        }

        // 3. Built-in expanded Japanese dictionary
        auto bit = _builtIn.find(reading);
        if (bit != _builtIn.end()) {
            for (const auto& w : bit->second) {
                addCand(w, L"", false, false);
            }
        }

        // 4. Windows MS-IME IFELanguage fallback
        if (useMsImeFallback && !reading.empty() && !isEn) {
            QueryMsIme(reading, [&](const std::wstring& t, const std::wstring& a) {
                addCand(t, a, false, false);
            });
        }

        // 5. Katakana & Hiragana fallbacks
        if (!reading.empty()) {
            std::wstring kata = RomajiConverter::HiraganaToKatakana(reading);
            if (kata != reading) {
                addCand(kata, L"カタカナ", false, false);
            }
            addCand(reading, L"ひらがな", false, false);
        }

        // 6. Direct ASCII fallback (always available for mixed input!)
        if (!rawAscii.empty() && rawAscii != reading) {
            addCand(rawAscii, L"英字", false, false);
        }

        if ((int)result.size() > maxCandidates) {
            result.resize(maxCandidates);
        }
        return result;
    }

    size_t GetBuiltInWordCount() const {
        size_t total = _englishWords.size();
        for (const auto& kv : _builtIn) total += kv.second.size();
        return total;
    }

private:
    std::unordered_map<std::wstring, std::vector<CandidateItem>> _userDict;
    std::unordered_map<std::wstring, std::vector<std::wstring>> _builtIn;
    std::unordered_set<std::wstring> _englishWords;
    FILETIME _lastDictWrite = {};
    IAddyFELanguage* _feLang = nullptr;
    bool _feLangAttempted = false;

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
        InitMsIme();
        if (!_feLang) return;

        ADDY_MORRSLT* pRes = nullptr;
        HRESULT hr = _feLang->GetJMorphResult(
            FELANG_REQ_CONV,
            FELANG_CMODE_PHRASEPREDICT | FELANG_CMODE_BESTFIRST | FELANG_CMODE_MERGECAND,
            (INT)reading.size(), reading.c_str(), nullptr, &pRes);
        if (SUCCEEDED(hr) && pRes) {
            if (pRes->pwchOutput && pRes->cchOutput > 0) {
                addCand(std::wstring(pRes->pwchOutput, pRes->cchOutput), L"");
            }
            CoTaskMemFree(pRes);
        }

        pRes = nullptr;
        hr = _feLang->GetJMorphResult(
            FELANG_REQ_CONV,
            FELANG_CMODE_SINGLECONVERT | FELANG_CMODE_NOINVISIBLECHAR,
            (INT)reading.size(), reading.c_str(), nullptr, &pRes);
        if (SUCCEEDED(hr) && pRes) {
            if (pRes->pwchOutput && pRes->cchOutput > 0) {
                addCand(std::wstring(pRes->pwchOutput, pRes->cchOutput), L"");
            }
            CoTaskMemFree(pRes);
        }

        BSTR bIn = SysAllocStringLen(reading.c_str(), (UINT)reading.size());
        if (bIn) {
            BSTR bOut = nullptr;
            if (SUCCEEDED(_feLang->GetConversion(bIn, 1, -1, &bOut)) && bOut) {
                addCand(std::wstring(bOut, SysStringLen(bOut)), L"");
                SysFreeString(bOut);
            }
            SysFreeString(bIn);
        }
    }

    void ReloadUserDictIfChanged() {
        std::wstring path = SettingsManager::GetUserDictPath();
        WIN32_FILE_ATTRIBUTE_DATA fad = {};
        if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad)) return;
        if (fad.ftLastWriteTime.dwLowDateTime == _lastDictWrite.dwLowDateTime &&
            fad.ftLastWriteTime.dwHighDateTime == _lastDictWrite.dwHighDateTime) return;
        _lastDictWrite = fad.ftLastWriteTime;

        HANDLE hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hFile == INVALID_HANDLE_VALUE) return;
        DWORD size = GetFileSize(hFile, nullptr);
        if (size == INVALID_FILE_SIZE || size > 16 * 1024 * 1024) { CloseHandle(hFile); return; }
        std::string utf8(size, '\0');
        DWORD readBytes = 0;
        ReadFile(hFile, &utf8[0], size, &readBytes, nullptr);
        CloseHandle(hFile);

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

            std::vector<std::wstring> cols;
            size_t start = 0;
            while (true) {
                size_t tab = line.find(L'\t', start);
                if (tab == std::wstring::npos) { cols.push_back(line.substr(start)); break; }
                cols.push_back(line.substr(start, tab - start));
                start = tab + 1;
            }
            if (cols.size() >= 2 && !cols[0].empty() && !cols[1].empty()) {
                std::wstring ann = (cols.size() >= 3 && !cols[2].empty()) ? cols[2] : L"ユーザー辞書";
                _userDict[cols[0]].push_back({ cols[1], ann, true, false });
            }
        }
    }

    void InitBuiltInJapaneseDict() {
        // Addy & IME terms
        _builtIn[L"あでぃ"] = { L"Addy IME", L"Addy" };
        _builtIn[L"あいえむいー"] = { L"IME" };
        _builtIn[L"にほんご"] = { L"日本語" };
        _builtIn[L"えいご"] = { L"英語" };
        _builtIn[L"へんかん"] = { L"変換", L"返還" };
        _builtIn[L"じどうへんかん"] = { L"自動変換" };
        _builtIn[L"ごへんかん"] = { L"誤変換" };
        _builtIn[L"ごく"] = { L"語句" };
        _builtIn[L"ついか"] = { L"追加" };
        _builtIn[L"せってい"] = { L"設定" };
        _builtIn[L"じしょ"] = { L"辞書" };
        _builtIn[L"たんご"] = { L"単語" };
        _builtIn[L"とうろく"] = { L"登録" };
        _builtIn[L"にゅうりょく"] = { L"入力" };
        _builtIn[L"かくてい"] = { L"確定" };
        _builtIn[L"こうほ"] = { L"候補" };
        _builtIn[L"しょーとかっと"] = { L"ショートカット" };
        _builtIn[L"いんすとーらー"] = { L"インストーラー" };
        _builtIn[L"いんすとーる"] = { L"インストール" };
        _builtIn[L"あんいんすとーる"] = { L"アンインストール" };

        // Daily greetings & conversation
        _builtIn[L"おはよう"] = { L"おはよう", L"お早う" };
        _builtIn[L"おはようございます"] = { L"おはようございます", L"お早うございます" };
        _builtIn[L"こんにちは"] = { L"こんにちは", L"今日は" };
        _builtIn[L"こんばんは"] = { L"こんばんは", L"今晩は" };
        _builtIn[L"ありがとう"] = { L"ありがとう", L"有難う" };
        _builtIn[L"ありがとうございます"] = { L"ありがとうございます", L"有難うございます" };
        _builtIn[L"よろしく"] = { L"よろしく", L"宜しく" };
        _builtIn[L"おねがいします"] = { L"お願いします", L"お願い致します" };
        _builtIn[L"よろしくおねがいします"] = { L"よろしくお願いします", L"宜しくお願い致します" };
        _builtIn[L"おつかれさま"] = { L"お疲れ様", L"お疲れさま" };
        _builtIn[L"おつかれさまです"] = { L"お疲れ様です", L"お疲れさまです" };
        _builtIn[L"すみません"] = { L"すみません", L"済みません" };
        _builtIn[L"ごめんなさい"] = { L"ごめんなさい" };
        _builtIn[L"もうしわけありません"] = { L"申し訳ありません", L"申し訳ございません" };
        _builtIn[L"しょうちしました"] = { L"承知しました", L"承知いたしました" };
        _builtIn[L"りょうかい"] = { L"了解", L"了解です" };
        _builtIn[L"かしこまりました"] = { L"畏まりました", L"かしこまりました" };
        _builtIn[L"おせわになっております"] = { L"お世話になっております" };
        _builtIn[L"しつれいします"] = { L"失礼します", L"失礼いたします" };
        _builtIn[L"だいじょうぶ"] = { L"大丈夫" };
        _builtIn[L"わかった"] = { L"分かった", L"わかった" };
        _builtIn[L"わかりました"] = { L"分かりました", L"わかりました" };

        // Time & Dates
        _builtIn[L"いま"] = { L"今", L"居間" };
        _builtIn[L"きょう"] = { L"今日", L"京", L"強" };
        _builtIn[L"あした"] = { L"明日" };
        _builtIn[L"あす"] = { L"明日" };
        _builtIn[L"あさって"] = { L"明後日" };
        _builtIn[L"きのう"] = { L"昨日", L"機能" };
        _builtIn[L"さくじつ"] = { L"昨日" };
        _builtIn[L"ほんじつ"] = { L"本日" };
        _builtIn[L"こんしゅう"] = { L"今週" };
        _builtIn[L"らいしゅう"] = { L"来週" };
        _builtIn[L"せんしゅう"] = { L"先週" };
        _builtIn[L"こんげつ"] = { L"今月" };
        _builtIn[L"らいげつ"] = { L"来月" };
        _builtIn[L"せんげつ"] = { L"先月" };
        _builtIn[L"ことし"] = { L"今年" };
        _builtIn[L"らいねん"] = { L"来年" };
        _builtIn[L"きょねん"] = { L"去年" };
        _builtIn[L"じかん"] = { L"時間" };
        _builtIn[L"にちじ"] = { L"日時" };
        _builtIn[L"よてい"] = { L"予定" };
        _builtIn[L"きげん"] = { L"期限", L"機嫌" };
        _builtIn[L"しめきり"] = { L"締切", L"締め切り" };

        // Business & Work
        _builtIn[L"しごと"] = { L"仕事" };
        _builtIn[L"かいぎ"] = { L"会議" };
        _builtIn[L"うちあわせ"] = { L"打ち合わせ", L"打合せ" };
        _builtIn[L"しりょう"] = { L"資料", L"飼料" };
        _builtIn[L"ほうこく"] = { L"報告" };
        _builtIn[L"れんらく"] = { L"連絡" };
        _builtIn[L"そうだん"] = { L"相談" };
        _builtIn[L"かくにん"] = { L"確認" };
        _builtIn[L"しゅうせい"] = { L"修正" };
        _builtIn[L"へんこう"] = { L"変更" };
        _builtIn[L"こうしん"] = { L"更新", L"行進" };
        _builtIn[L"さくせい"] = { L"作成", L"作製" };
        _builtIn[L"さくじょ"] = { L"削除" };
        _builtIn[L"ほぞん"] = { L"保存" };
        _builtIn[L"そうしん"] = { L"送信" };
        _builtIn[L"じゅしん"] = { L"受信" };
        _builtIn[L"へんしん"] = { L"返信", L"変身" };
        _builtIn[L"てんぷ"] = { L"添付" };
        _builtIn[L"きょうゆう"] = { L"共有" };
        _builtIn[L"かんり"] = { L"管理" };
        _builtIn[L"たいおう"] = { L"対応" };
        _builtIn[L"じゅんび"] = { L"準備" };
        _builtIn[L"かんりょう"] = { L"完了" };
        _builtIn[L"しんちょく"] = { L"進捗" };
        _builtIn[L"かだい"] = { L"課題", L"過大" };
        _builtIn[L"もんだい"] = { L"問題" };
        _builtIn[L"かいけつ"] = { L"解決" };
        _builtIn[L"ていあん"] = { L"提案" };
        _builtIn[L"けんとう"] = { L"検討", L"健闘" };
        _builtIn[L"しょうにん"] = { L"承認", L"証人" };
        _builtIn[L"いらい"] = { L"依頼", L"以来" };
        _builtIn[L"たんとう"] = { L"担当" };
        _builtIn[L"ぷろじぇくと"] = { L"プロジェクト" };
        _builtIn[L"すけじゅーる"] = { L"スケジュール" };
        _builtIn[L"みーてぃんぐ"] = { L"ミーティング" };
        _builtIn[L"めーる"] = { L"メール" };
        _builtIn[L"ちゃっと"] = { L"チャット" };
        _builtIn[L"でーた"] = { L"データ" };

        // Software & IT / Programming
        _builtIn[L"かいはつ"] = { L"開発" };
        _builtIn[L"せっけい"] = { L"設計" };
        _builtIn[L"じっそう"] = { L"実装" };
        _builtIn[L"しよう"] = { L"仕様", L"使用", L"しよう" };
        _builtIn[L"しようしょ"] = { L"仕様書" };
        _builtIn[L"きのう"] = { L"機能", L"昨日" };
        _builtIn[L"てすと"] = { L"テスト" };
        _builtIn[L"けんしょう"] = { L"検証", L"懸賞" };
        _builtIn[L"ばぐ"] = { L"バグ" };
        _builtIn[L"えらー"] = { L"エラー" };
        _builtIn[L"でばっぐ"] = { L"デバッグ" };
        _builtIn[L"びるど"] = { L"ビルド" };
        _builtIn[L"りりーす"] = { L"リリース" };
        _builtIn[L"ばーじょん"] = { L"バージョン" };
        _builtIn[L"あっぷでーと"] = { L"アップデート" };
        _builtIn[L"そふと"] = { L"ソフト" };
        _builtIn[L"あぷり"] = { L"アプリ" };
        _builtIn[L"しすてむ"] = { L"システム" };
        _builtIn[L"さーばー"] = { L"サーバー" };
        _builtIn[L"くらいあんと"] = { L"クライアント" };
        _builtIn[L"でざいん"] = { L"デザイン" };
        _builtIn[L"がめん"] = { L"画面" };
        _builtIn[L"ぼたん"] = { L"ボタン" };
        _builtIn[L"めにゅー"] = { L"メニュー" };
        _builtIn[L"うぃんどう"] = { L"ウィンドウ" };
        _builtIn[L"うぃんどうず"] = { L"Windows", L"ウィンドウズ" };
        _builtIn[L"だーくもーど"] = { L"ダークモード" };
        _builtIn[L"らいともーど"] = { L"ライトモード" };
        _builtIn[L"てーま"] = { L"テーマ" };
        _builtIn[L"ふぁいる"] = { L"ファイル" };
        _builtIn[L"ふぉるだ"] = { L"フォルダ", L"フォルダー" };
        _builtIn[L"ぱそこん"] = { L"パソコン", L"PC" };
        _builtIn[L"きーぼーど"] = { L"キーボード" };
        _builtIn[L"まうす"] = { L"マウス" };
        _builtIn[L"もにたー"] = { L"モニター" };
        _builtIn[L"いんたーねっと"] = { L"インターネット" };
        _builtIn[L"ぶらうざ"] = { L"ブラウザ" };
        _builtIn[L"けんさく"] = { L"検索" };
        _builtIn[L"だうんろーど"] = { L"ダウンロード" };
        _builtIn[L"あっぷろーど"] = { L"アップロード" };
        _builtIn[L"ろぐいん"] = { L"ログイン" };
        _builtIn[L"ぱすわーど"] = { L"パスワード" };
        _builtIn[L"あかうんと"] = { L"アカウント" };
        _builtIn[L"せきゅりてぃ"] = { L"セキュリティ" };
        _builtIn[L"ばっくあっぷ"] = { L"バックアップ" };
        _builtIn[L"こーど"] = { L"コード" };
        _builtIn[L"そーす"] = { L"ソース" };
        _builtIn[L"ぷろぐらむ"] = { L"プログラム" };
        _builtIn[L"ぷろぐらみんぐ"] = { L"プログラミング" };
        _builtIn[L"でーたべーす"] = { L"データベース" };
        _builtIn[L"くらうど"] = { L"クラウド" };
        _builtIn[L"えーあい"] = { L"AI" };
        _builtIn[L"ぎっとはぶ"] = { L"GitHub" };
        _builtIn[L"ぱいそん"] = { L"Python", L"パイソン" };
        _builtIn[L"ぐーぐる"] = { L"Google", L"グーグル" };
        _builtIn[L"ゆーちゅーぶ"] = { L"YouTube", L"ユーチューブ" };
        _builtIn[L"えくせる"] = { L"Excel", L"エクセル" };
        _builtIn[L"わーど"] = { L"Word", L"ワード" };
        _builtIn[L"ぱわーぽいんと"] = { L"PowerPoint", L"パワーポイント" };

        // Common nouns, adjectives & verbs
        _builtIn[L"かんたん"] = { L"簡単", L"感嘆" };
        _builtIn[L"べんり"] = { L"便利" };
        _builtIn[L"はやい"] = { L"早い", L"速い" };
        _builtIn[L"あたらしい"] = { L"新しい" };
        _builtIn[L"ふるい"] = { L"古い" };
        _builtIn[L"おおきい"] = { L"大きい" };
        _builtIn[L"ちいさい"] = { L"小さい" };
        _builtIn[L"たかい"] = { L"高い" };
        _builtIn[L"やすい"] = { L"安い" };
        _builtIn[L"おおい"] = { L"多い" };
        _builtIn[L"すくない"] = { L"少ない" };
        _builtIn[L"よい"] = { L"良い", L"善い" };
        _builtIn[L"わるい"] = { L"悪い" };
        _builtIn[L"しろ"] = { L"白", L"城" };
        _builtIn[L"くろ"] = { L"黒" };
        _builtIn[L"あお"] = { L"青" };
        _builtIn[L"あか"] = { L"赤" };
        _builtIn[L"みどり"] = { L"緑" };
        _builtIn[L"ひだり"] = { L"左" };
        _builtIn[L"みぎ"] = { L"右" };
        _builtIn[L"うえ"] = { L"上" };
        _builtIn[L"した"] = { L"下" };
        _builtIn[L"まえ"] = { L"前" };
        _builtIn[L"うしろ"] = { L"後ろ" };
        _builtIn[L"なか"] = { L"中", L"仲" };
        _builtIn[L"そと"] = { L"外" };
        _builtIn[L"ひと"] = { L"人" };
        _builtIn[L"わたし"] = { L"私", L"わたし" };
        _builtIn[L"じぶん"] = { L"自分" };
        _builtIn[L"みんな"] = { L"皆", L"みんな" };
        _builtIn[L"ともだち"] = { L"友達", L"友だち" };
        _builtIn[L"かぞく"] = { L"家族" };
        _builtIn[L"かいしゃ"] = { L"会社" };
        _builtIn[L"がっこう"] = { L"学校" };
        _builtIn[L"いえ"] = { L"家" };
        _builtIn[L"へや"] = { L"部屋" };
        _builtIn[L"ばしょ"] = { L"場所" };
        _builtIn[L"てんき"] = { L"天気" };
        _builtIn[L"あめ"] = { L"雨", L"飴" };
        _builtIn[L"はれ"] = { L"晴れ" };
        _builtIn[L"くもり"] = { L"曇り" };
        _builtIn[L"ゆき"] = { L"雪" };
        _builtIn[L"みず"] = { L"水" };
        _builtIn[L"ごはん"] = { L"ご飯", L"ごはん" };
        _builtIn[L"おちゃ"] = { L"お茶" };
        _builtIn[L"こーひー"] = { L"コーヒー", L"珈琲" };
        _builtIn[L"でんしゃ"] = { L"電車" };
        _builtIn[L"くるま"] = { L"車" };
        _builtIn[L"えき"] = { L"駅" };
        _builtIn[L"みち"] = { L"道" };
        _builtIn[L"おかね"] = { L"お金" };
        _builtIn[L"めも"] = { L"メモ" };
        _builtIn[L"のーと"] = { L"ノート" };
        _builtIn[L"ほん"] = { L"本" };
        _builtIn[L"しゃしん"] = { L"写真" };
        _builtIn[L"がぞう"] = { L"画像" };
        _builtIn[L"どうが"] = { L"動画" };
        _builtIn[L"おんがく"] = { L"音楽" };
        _builtIn[L"げーむ"] = { L"ゲーム" };
        _builtIn[L"にゅーす"] = { L"ニュース" };
        _builtIn[L"せかい"] = { L"世界" };
        _builtIn[L"にほん"] = { L"日本" };
        _builtIn[L"とうきょう"] = { L"東京" };
        _builtIn[L"おおさか"] = { L"大阪" };
        _builtIn[L"なごや"] = { L"名古屋" };
        _builtIn[L"ふくおか"] = { L"福岡" };
        _builtIn[L"さっぽろ"] = { L"札幌" };
        _builtIn[L"よこはま"] = { L"横浜" };
        _builtIn[L"きょうと"] = { L"京都" };

        // Useful symbols & arrows
        _builtIn[L"やじるし"] = { L"→", L"←", L"↑", L"↓", L"⇒", L"⇔" };
        _builtIn[L"ほし"] = { L"★", L"☆", L"星" };
        _builtIn[L"まる"] = { L"○", L"●", L"◎", L"丸" };
        _builtIn[L"ばつ"] = { L"×", L"✕", L"罰" };
        _builtIn[L"さんかく"] = { L"△", L"▲", L"▽", L"▼", L"三角" };
        _builtIn[L"しかく"] = { L"□", L"■", L"資格", L"四角" };
        _builtIn[L"ちぇっく"] = { L"✓", L"✔", L"チェック" };
        _builtIn[L"こめ"] = { L"※", L"米" };
        _builtIn[L"ゆうびん"] = { L"〒", L"郵便" };
        _builtIn[L"ぱーせんと"] = { L"%", L"％", L"パーセント" };
    }

    void InitEnglishDict() {
        static const wchar_t* kWords[] = {
            // Common everyday English
            L"hello", L"world", L"yes", L"no", L"ok", L"okay", L"thank", L"thanks", L"sorry", L"please",
            L"good", L"great", L"nice", L"best", L"new", L"old", L"open", L"close", L"save", L"load",
            L"start", L"stop", L"run", L"exit", L"quit", L"help", L"home", L"back", L"next", L"prev",
            L"add", L"edit", L"delete", L"remove", L"create", L"make", L"copy", L"paste", L"cut", L"undo",
            L"redo", L"find", L"search", L"view", L"show", L"hide", L"list", L"menu", L"item", L"page",
            L"text", L"word", L"line", L"name", L"type", L"mode", L"dark", L"light", L"auto", L"theme",
            L"color", L"black", L"white", L"blue", L"green", L"red", L"size", L"width", L"height", L"top",
            L"left", L"right", L"bottom", L"center", L"time", L"date", L"day", L"week", L"month", L"year",
            L"today", L"now", L"check", L"test", L"pass", L"fail", L"fix", L"bug", L"error", L"warn",
            L"info", L"debug", L"log", L"note", L"memo", L"todo", L"done", L"ready", L"wait", L"true",
            L"false", L"null", L"none", L"all", L"any", L"some", L"more", L"less", L"high", L"low",
            L"fast", L"slow", L"easy", L"simple", L"smart", L"free", L"pro", L"dev", L"beta", L"alpha",

            // Tech, OS, Web & Dev
            L"addy", L"ime", L"app", L"apps", L"soft", L"tool", L"tools", L"code", L"coding", L"script",
            L"build", L"clean", L"setup", L"install", L"update", L"upgrade", L"patch", L"release", L"version",
            L"config", L"setting", L"settings", L"option", L"options", L"profile", L"default", L"custom",
            L"user", L"users", L"admin", L"guest", L"login", L"logout", L"signin", L"signup", L"password",
            L"token", L"auth", L"key", L"keys", L"shortcut", L"hotkey", L"enter", L"shift", L"ctrl", L"alt",
            L"space", L"tab", L"esc", L"escape", L"click", L"press", L"input", L"output", L"print", L"read",
            L"write", L"file", L"files", L"folder", L"path", L"dir", L"root", L"disk", L"drive", L"cloud",
            L"local", L"remote", L"host", L"port", L"http", L"https", L"www", L"url", L"uri", L"web",
            L"site", L"link", L"mail", L"email", L"chat", L"post", L"send", L"get", L"set", L"put",
            L"api", L"sdk", L"cli", L"gui", L"ui", L"ux", L"os", L"pc", L"cpu", L"gpu", L"ram", L"ssd",
            L"usb", L"wifi", L"lan", L"vpn", L"dns", L"ip", L"tcp", L"udp", L"ssh", L"ssl", L"tls",
            L"html", L"css", L"js", L"ts", L"jsx", L"tsx", L"json", L"xml", L"yaml", L"toml", L"csv", L"tsv",
            L"sql", L"db", L"pdf", L"png", L"jpg", L"jpeg", L"gif", L"svg", L"webp", L"mp3", L"mp4", L"wav",
            L"zip", L"tar", L"exe", L"dll", L"msi", L"iso", L"md", L"txt", L"doc", L"docx", L"xls", L"xlsx",
            L"git", L"github", L"gitlab", L"commit", L"push", L"pull", L"merge", L"branch", L"clone", L"fork",
            L"npm", L"node", L"nodejs", L"react", L"vue", L"next", L"vite", L"python", L"pip", L"rust",
            L"cargo", L"java", L"kotlin", L"swift", L"dart", L"flutter", L"dotnet", L"csharp", L"cpp",
            L"cmake", L"clang", L"gcc", L"mingw", L"llvm", L"docker", L"linux", L"ubuntu", L"windows",
            L"macos", L"mac", L"android", L"ios", L"iphone", L"ipad", L"chrome", L"edge", L"firefox",
            L"safari", L"google", L"apple", L"microsoft", L"amazon", L"youtube", L"twitter", L"discord",
            L"slack", L"notion", L"figma", L"canva", L"excel", L"word", L"outlook", L"teams", L"zoom",
            L"server", L"client", L"proxy", L"cache", L"queue", L"stack", L"heap", L"array", L"class",
            L"struct", L"enum", L"func", L"async", L"await", L"import", L"export", L"return", L"const",
            L"static", L"public", L"private", L"string", L"int", L"bool", L"float", L"double", L"void",
            L"model", L"view", L"data", L"state", L"store", L"event", L"window", L"dialog", L"button",
            L"panel", L"grid", L"icon", L"logo", L"image", L"video", L"audio", L"font", L"style", L"design"
        };
        for (const wchar_t* w : kWords) {
            _englishWords.insert(w);
        }
    }
};
