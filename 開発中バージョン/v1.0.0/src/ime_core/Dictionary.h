#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <algorithm>
#include "Settings.h"
#include "MappedDict.h"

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

        // Digits are ALWAYS half-width!
        if (ch >= L'0' && ch <= L'9') {
            FlushPendingN(romajiBuf, outKana);
            outKana += ch;
            return;
        }

        bool prevIsDigit = (!outKana.empty() && outKana.back() >= L'0' && outKana.back() <= L'9');
        bool useHalfPeriod = preferHalfPeriod || prevIsDigit || punctMode == L"en" || punctMode == L"mixed";
        bool useHalfComma = preferHalfPeriod || prevIsDigit || punctMode == L"en";

        if (ch == L'-') { FlushPendingN(romajiBuf, outKana); outKana += (prevIsDigit ? L"-" : L"ー"); return; }
        if (ch == L'.') { FlushPendingN(romajiBuf, outKana); outKana += (useHalfPeriod ? L"." : L"。"); return; }
        if (ch == L',') { FlushPendingN(romajiBuf, outKana); outKana += (useHalfComma ? L"," : L"、"); return; }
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
        InitFallbackBuiltInDict();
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

    void EnsureLoaded(HINSTANCE hInst = nullptr) {
        if (!_systemDictLoaded) {
            OpenMappedDicts(hInst);
            _systemDictLoaded = true;
        }
        ReloadUserDictIfChanged();
        ReloadLearningIfChanged();
    }

    void RecordLearning(const std::wstring& reading, const std::wstring& surface) {
        if (reading.empty() || surface.empty()) return;
        // Update in-memory learning cache (most recent = highest priority)
        auto& vec = _learningDict[reading];
        vec.erase(std::remove(vec.begin(), vec.end(), surface), vec.end());
        vec.push_back(surface);
        if (vec.size() > 8) vec.erase(vec.begin());

        // Persist to %LOCALAPPDATA%\AddyIME\learning.tsv
        std::wstring path = SettingsManager::GetLearningPath();
        HANDLE hFile = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hFile != INVALID_HANDLE_VALUE) {
            std::string line = SettingsManager::WideToUtf8(reading) + "\t" + SettingsManager::WideToUtf8(surface) + "\n";
            DWORD written = 0;
            WriteFile(hFile, line.c_str(), (DWORD)line.size(), &written, nullptr);
            CloseHandle(hFile);
            WIN32_FILE_ATTRIBUTE_DATA fad = {};
            if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad)) {
                _lastLearnWrite = fad.ftLastWriteTime;
            }
        }
    }

    bool OpenMappedDictsFromPaths(const std::wstring& jpBinPath, const std::wstring& enBinPath) {
        bool ok1 = _mappedJp.Open(jpBinPath);
        bool ok2 = _mappedEn.Open(enBinPath);
        _systemDictLoaded = true;
        return ok1 && ok2;
    }

    bool HasSystemWord(const std::wstring& reading) const {
        if (_mappedJp.IsOpen() && _mappedJp.Contains(reading)) return true;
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
            if (_mappedEn.ContainsLowerAscii(ascii)) return true;
        }
        return _englishWords.find(lower) != _englishWords.end();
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

        if (hasUpper) return true;
        if (hasDigitOrSym) return true;

        // Avoid misclassifying short lowercase Japanese romaji as English
        std::wstring cleanKana;
        bool isCleanKana = _romajiHelper.ConvertsCleanlyToKana(lower, cleanKana);
        if (isCleanKana) {
            if (lower.size() <= 2) return false;
            if (HasSystemWord(cleanKana) || _userDict.find(cleanKana) != _userDict.end()) {
                return false;
            }
        }

        if (IsEnglishWord(lower)) return true;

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

    // High-precision EN+JP inline mixed segment converter!
    // e.g. "Windowsno" -> "Windowsの", "APIwoyobu" -> "APIを呼ぶ", "GitHubni" -> "GitHubに", "v0.3.0desu" -> "v0.3.0です"
    bool TryMixedSegmentConvert(const std::wstring& rawAscii, bool useMsImeFallback, std::wstring& outMixed) {
        if (rawAscii.size() < 3) return false;

        // Try splitting rawAscii into [enPart][jpRomajiPart]
        // Case A: Leading uppercase/camelCase/acronym/version token + trailing lowercase Japanese romaji
        size_t bestSplit = 0;

        // Find longest prefix that is an English word / acronym / version token where suffix cleanly converts to Hiragana
        for (size_t split = rawAscii.size() - 1; split >= 2; --split) {
            std::wstring prefix = rawAscii.substr(0, split);
            std::wstring suffix = rawAscii.substr(split);

            // Suffix must be lowercase letters (Japanese romaji)
            bool suffixAllLower = true;
            for (wchar_t c : suffix) {
                if (!(c >= L'a' && c <= L'z')) { suffixAllLower = false; break; }
            }
            if (!suffixAllLower) continue;

            // Prefix must be a strong English token:
            // - starts with uppercase & is a known English word or acronym (2+ chars, e.g. Windows, GitHub, API, Addy, Python)
            // - or contains digits (e.g. v0.3.0, Windows11)
            // - or is a known English word of length >= 3 (e.g. python, github, hello, code)
            bool prefixStrongEn = false;
            bool prefixAllUpper = true;
            bool prefixHasDigit = false;
            for (wchar_t c : prefix) {
                if (!(c >= L'A' && c <= L'Z')) prefixAllUpper = false;
                if (c >= L'0' && c <= L'9') prefixHasDigit = true;
            }

            if (prefixAllUpper && prefix.size() >= 2) {
                prefixStrongEn = true; // e.g., API, URL, IME, AI, PC
            } else if (prefixHasDigit && prefix.size() >= 2 &&
                       ((prefix.back() >= L'0' && prefix.back() <= L'9') || (prefix.back() >= L'A' && prefix.back() <= L'Z'))) {
                prefixStrongEn = true; // e.g., v0.3.0, mp4, Windows11
            } else if (prefix[0] >= L'A' && prefix[0] <= L'Z' && IsEnglishWord(prefix)) {
                prefixStrongEn = true; // e.g., Windows, GitHub, Addy, Python
            } else if (prefix.size() >= 4 && IsEnglishWord(prefix)) {
                std::wstring tmpKana;
                if (!_romajiHelper.ConvertsCleanlyToKana(prefix, tmpKana)) {
                    prefixStrongEn = true; // e.g., python, github, docker, script (clearly non-Japanese romaji)
                }
            }

            if (!prefixStrongEn) continue;

            // Verify suffix cleanly converts to Hiragana AND is not itself an English suffix making prefix+suffix one English word
            if (IsEnglishWord(rawAscii)) return false;

            std::wstring jpKana;
            if (_romajiHelper.ConvertsCleanlyToKana(suffix, jpKana) && !jpKana.empty()) {
                bestSplit = split;
                break;
            }
        }

        if (bestSplit == 0) return false;

        std::wstring enPart = rawAscii.substr(0, bestSplit);
        std::wstring jpRomaji = rawAscii.substr(bestSplit);
        std::wstring jpKana;
        _romajiHelper.ConvertsCleanlyToKana(jpRomaji, jpKana);

        // Convert the Japanese part (keep single Japanese particle as Hiragana; otherwise system dict / MS-IME)
        std::wstring jpConverted = jpKana;
        static const wchar_t kMixedParticles[] = L"はがをにでとのもへや";
        if (!(jpKana.size() == 1 && wcschr(kMixedParticles, jpKana[0]) != nullptr)) {
            std::vector<MappedCandEntry> mc;
            if (_mappedJp.IsOpen() && _mappedJp.Lookup(jpKana, mc, 1) && !mc.empty()) {
                jpConverted = mc[0].text;
            } else {
                auto sit = _systemDict.find(jpKana);
                if (sit != _systemDict.end() && !sit->second.empty()) {
                    jpConverted = sit->second[0].text;
                } else if (useMsImeFallback && jpKana.size() >= 2) {
                    std::wstring msTop;
                    QueryMsIme(jpKana, [&](const std::wstring& t, const std::wstring&) {
                        if (msTop.empty() && !t.empty()) msTop = t;
                    });
                    if (!msTop.empty()) jpConverted = msTop;
                }
            }
        }

        outMixed = enPart + jpConverted;
        return true;
    }

    // Split a sentence reading into individual word/clause readings for Space-key clause conversion!
    std::vector<std::wstring> SegmentIntoClauses(const std::wstring& reading, bool useMsImeFallback) {
        std::vector<std::wstring> clauses;
        if (reading.empty()) return clauses;

        // 1. Try MS-IME IFELanguage plural-clause morphological segmentation (pWDD)
        if (useMsImeFallback && reading.size() >= 2) {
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
                        for (int i = 0; i < pRes->cWDD; ++i) {
                            size_t pos = pRes->pWDD[i].wReadPos;
                            size_t len = pRes->pWDD[i].cchRead;
                            if (len == 0 || pos + len > reading.size()) {
                                valid = false;
                                break;
                            }
                            if (pos > covered) {
                                msClauses.push_back(reading.substr(covered, pos - covered));
                            }
                            msClauses.push_back(reading.substr(pos, len));
                            covered = pos + len;
                        }
                        if (valid && covered < reading.size()) {
                            msClauses.push_back(reading.substr(covered));
                        }
                        if (valid && msClauses.size() >= 2) {
                            CoTaskMemFree(pRes);
                            return msClauses;
                        }
                    }
                    CoTaskMemFree(pRes);
                }
            }
        }

        // 2. Dictionary longest-match + Japanese particle boundary segmentation fallback
        static const wchar_t* kTwoCharParticles[] = { L"から", L"まで", L"より", L"ので", L"のに", L"けど", L"です", L"ます", L"した", L"ない" };
        static const wchar_t kOneCharParticles[] = L"はがをにでとのもへや";

        size_t i = 0;
        std::wstring current;
        while (i < reading.size()) {
            // Try longest match in userDict or systemDict (length 2..12)
            size_t matchLen = 0;
            size_t maxTry = std::min((size_t)12, reading.size() - i);
            for (size_t len = maxTry; len >= 2; --len) {
                std::wstring sub = reading.substr(i, len);
                if (_userDict.find(sub) != _userDict.end() || HasSystemWord(sub)) {
                    matchLen = len;
                    break;
                }
            }

            if (matchLen >= 2) {
                if (!current.empty()) {
                    clauses.push_back(current);
                    current.clear();
                }
                std::wstring seg = reading.substr(i, matchLen);
                i += matchLen;
                // Attach immediate trailing 1-char particle if any (e.g., きょう + は -> きょうは)
                if (i < reading.size() && wcschr(kOneCharParticles, reading[i]) != nullptr) {
                    seg += reading[i];
                    ++i;
                }
                clauses.push_back(seg);
                continue;
            }

            // Check 2-char particle/ending
            bool matchedParticle = false;
            for (const wchar_t* p2 : kTwoCharParticles) {
                if (i + 2 <= reading.size() && reading.compare(i, 2, p2) == 0) {
                    current += p2;
                    clauses.push_back(current);
                    current.clear();
                    i += 2;
                    matchedParticle = true;
                    break;
                }
            }
            if (matchedParticle) continue;

            current += reading[i];
            if (wcschr(kOneCharParticles, reading[i]) != nullptr && current.size() >= 2) {
                clauses.push_back(current);
                current.clear();
            }
            ++i;
        }
        if (!current.empty()) {
            clauses.push_back(current);
        }
        if (clauses.empty()) {
            clauses.push_back(reading);
        }
        return clauses;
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
            auto cands = Convert(clauses[i], clauses[i], useMsImeFallback, false, 1);
            if (!cands.empty()) {
                convertedPast += cands[0].text;
            } else {
                convertedPast += clauses[i];
            }
        }
        outDisplay = convertedPast + clauses.back() + romajiBuf;
        return true;
    }

    std::vector<CandidateItem> Convert(
        const std::wstring& reading,
        const std::wstring& rawAscii,
        bool useMsImeFallback,
        bool autoEnglishMix,
        int maxCandidates,
        bool autoCorrectTypo = true,
        bool enableLearning = true) {

        ReloadUserDictIfChanged();
        if (enableLearning) ReloadLearningIfChanged();
        std::vector<CandidateItem> result;
        std::unordered_set<std::wstring> seen;

        auto addCand = [&](const std::wstring& text, const std::wstring& ann, bool isUser,
                           bool isAutoEn = false, bool isTypoFix = false, bool isLearn = false) {
            if (text.empty()) return;
            if (seen.insert(text).second) {
                result.push_back({ text, ann, isUser, isAutoEn, isTypoFix, isLearn });
            }
        };

        // 1. User Dictionary (ALWAYS HIGHEST PRIORITY! Input-Key match first, then Reading match)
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
                for (auto rit = uit->second.rbegin(); rit != uit->second.rend(); ++rit) {
                    addCand(rit->text, rit->annotation, true, false, false, false);
                }
            }
        };
        checkUser(reading);
        if (rawAscii != reading) checkUser(rawAscii);

        // 1.1. Flexible punctuation toggle (。 <-> . <-> ． and 、 <-> , <-> ，)
        if (reading == L"。" || reading == L".") {
            addCand(reading, L"句点", false, false, false, false);
            addCand(reading == L"。" ? L"." : L"。", L"切替", false, false, false, false);
            addCand(L"．", L"全角", false, false, false, false);
        } else if (reading == L"、" || reading == L",") {
            addCand(reading, L"読点", false, false, false, false);
            addCand(reading == L"、" ? L"," : L"、", L"切替", false, false, false, false);
            addCand(L"，", L"全角", false, false, false, false);
        }

        // 1.2. Learned Conversion History (adapts to user's personal choices!)
        if (enableLearning && !reading.empty()) {
            auto lit = _learningDict.find(reading);
            if (lit != _learningDict.end()) {
                for (auto rit = lit->second.rbegin(); rit != lit->second.rend(); ++rit) {
                    addCand(*rit, L"学習", false, false, false, true);
                }
            }
        }

        // 1.5. Single Japanese particle stays Hiragana as #1 candidate
        static const wchar_t kParticles[] = L"はがをにでとのもへや";
        if (reading.size() == 1 && wcschr(kParticles, reading[0]) != nullptr) {
            addCand(reading, L"助詞", false, false, false, false);
        }

        // 2. High-precision Inline Mixed EN+JP Segment Conversion
        bool addedMixed = false;
        if (autoEnglishMix && !rawAscii.empty()) {
            std::wstring mixedText;
            if (TryMixedSegmentConvert(rawAscii, useMsImeFallback, mixedText)) {
                addCand(mixedText, L"日英混合", false, true, false, false);
                addedMixed = true;
            }
        }

        // 2.05. Pure ASCII version / numeric-alphanumeric tokens (e.g. v1.0.0, 0.9.1, 3.14, 192.168.1.1)
        // ALWAYS keep exact half-width ASCII as #1 candidate (prevent MS-IME from full-widthing v / . / digits!)
        if (!addedMixed && !rawAscii.empty()) {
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

        // 4. Zero-Copy Memory-Mapped Binary System Dictionary (addy_dict.bin)
        bool foundInSystem = false;
        if (_mappedJp.IsOpen() && !reading.empty()) {
            std::vector<MappedCandEntry> mc;
            if (_mappedJp.Lookup(reading, mc, (size_t)maxCandidates)) {
                foundInSystem = true;
                for (const auto& item : mc) {
                    addCand(item.text, item.annotation, false, false, false, false);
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

        // 4.5. Typo Auto-Correct fallback when reading wasn't found in dictionary (e.g. にほんこ->日本語, がこう->学校)
        if (autoCorrectTypo && !isEn && !addedMixed && !foundInSystem && !hasLeftoverAscii && reading.size() >= 2) {
            AddTypoCorrections(reading, rawAscii, addCand, 3);
        }

        // 5. Windows MS-IME IFELanguage fallback
        if (useMsImeFallback && !reading.empty() && !isEn && !hasLeftoverAscii) {
            QueryMsIme(reading, [&](const std::wstring& t, const std::wstring& a) {
                addCand(t, a, false, false, false, false);
            });
        }

        // 6. Katakana & Hiragana fallbacks
        if (!reading.empty()) {
            std::wstring kata = RomajiConverter::HiraganaToKatakana(reading);
            if (kata != reading) {
                addCand(kata, L"カタカナ", false, false, false, false);
            }
            addCand(reading, L"ひらがな", false, false, false, false);
        }

        // 7. Direct ASCII fallback
        if (!rawAscii.empty() && rawAscii != reading) {
            addCand(rawAscii, L"英字", false, false, false, false);
        }

        if ((int)result.size() > maxCandidates) {
            result.resize(maxCandidates);
        }
        return result;
    }

    size_t GetTotalBuiltInWordCount() const {
        if (_mappedJp.IsOpen() || _mappedEn.IsOpen()) {
            return (size_t)_mappedJp.TotalEntries() + (size_t)_mappedEn.WordCount();
        }
        size_t total = _englishWords.size();
        for (const auto& kv : _systemDict) total += kv.second.size();
        return total;
    }

private:
    MappedJpDict _mappedJp;
    MappedEnDict _mappedEn;
    std::unordered_map<std::wstring, std::vector<CandidateItem>> _userDict;
    std::unordered_map<std::wstring, std::vector<CandidateItem>> _userKeyDict;
    std::unordered_map<std::wstring, std::vector<std::wstring>> _learningDict;
    std::unordered_map<std::wstring, std::vector<CandidateItem>> _systemDict;
    std::unordered_set<std::wstring> _englishWords;
    RomajiConverter _romajiHelper;
    FILETIME _lastDictWrite = {};
    FILETIME _lastLearnWrite = {};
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
            std::vector<MappedCandEntry> mc;
            if (_mappedJp.IsOpen() && _mappedJp.Lookup(candKana, mc, 2) && !mc.empty()) {
                addCand(mc[0].text, L"自動補正", false, false, true, false);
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

    void ReloadLearningIfChanged() {
        std::wstring path = SettingsManager::GetLearningPath();
        WIN32_FILE_ATTRIBUTE_DATA fad = {};
        if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad)) {
            _learningDict.clear();
            _lastLearnWrite = {};
            return;
        }
        if (fad.ftLastWriteTime.dwLowDateTime == _lastLearnWrite.dwLowDateTime &&
            fad.ftLastWriteTime.dwHighDateTime == _lastLearnWrite.dwHighDateTime) return;
        _lastLearnWrite = fad.ftLastWriteTime;

        HANDLE hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hFile == INVALID_HANDLE_VALUE) return;
        DWORD size = GetFileSize(hFile, nullptr);
        if (size == INVALID_FILE_SIZE || size > 4 * 1024 * 1024) { CloseHandle(hFile); return; }
        std::string utf8(size, '\0');
        DWORD readBytes = 0;
        ReadFile(hFile, &utf8[0], size, &readBytes, nullptr);
        CloseHandle(hFile);

        _learningDict.clear();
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
                if (t1 < trimEnd && t1 > p && t1 + 1 < trimEnd) {
                    std::wstring r(p, t1 - p);
                    std::wstring s(t1 + 1, trimEnd - (t1 + 1));
                    auto& vec = _learningDict[r];
                    vec.erase(std::remove(vec.begin(), vec.end(), s), vec.end());
                    vec.push_back(s);
                    if (vec.size() > 8) vec.erase(vec.begin());
                }
            }
            p = (lineEnd < end) ? (lineEnd + 1) : end;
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
            if (!_mappedJp.IsOpen()) _mappedJp.Open(dir + L"addy_dict.bin");
            if (!_mappedEn.IsOpen()) _mappedEn.Open(dir + L"addy_en.bin");
            if (_mappedJp.IsOpen() && _mappedEn.IsOpen()) return;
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
        std::wstring path = SettingsManager::GetUserDictPath();
        WIN32_FILE_ATTRIBUTE_DATA fad = {};
        if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad)) return;
        if (fad.ftLastWriteTime.dwLowDateTime == _lastDictWrite.dwLowDateTime &&
            fad.ftLastWriteTime.dwHighDateTime == _lastDictWrite.dwHighDateTime) return;
        _lastDictWrite = fad.ftLastWriteTime;
        LoadUserDictFile(path);
    }

    void LoadUserDictFile(const std::wstring& path) {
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
        _userKeyDict.clear();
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
