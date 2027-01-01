// Ways of typing that tools\sim does not cover (input.py runs this). Personal files are read and written below the folder in
// ADDY_DATA only, never in the user's own folder.
//   inputsim <dict folder> <in.tsv> <out.tsv> <ms 0|1> text        keys, reading (* = what the keys give), expected -> result, clauses
//   inputsim ... learn <0|1> [<typed.tsv> <0|1>]                   romaji, reading, expected -> the same + result; before that the sentences
//                                                                  of typed.tsv are typed and committed: 0 = as shown, 1 = wrong clauses corrected from the list
//   inputsim ... scenarios                                         kind, reading 1, text 1, reading 2, text 2 -> kind, what happened to the first
//                                                                  sentence, text 2, second sentence before learning, after it, what was chosen
#include <windows.h>
#include <shlobj.h>
#include <string>
static HRESULT WINAPI SimFolder(HWND h, int id, HANDLE t, DWORD f, LPWSTR out) {
    if ((id & 0xff) == CSIDL_LOCAL_APPDATA) { const wchar_t* d = _wgetenv(L"ADDY_DATA"); if (!d) return E_FAIL; wcscpy(out, d); return S_OK; }
    return SHGetFolderPathW(h, id, t, f, out);
}
#define SHGetFolderPathW SimFolder
#if __has_include("LearnedPrefs.h")
#define V1210 // v1.2.10 and later: only choices from the list are learned; tuning values can be set
#endif
#define private public
#include "Dictionary.h"
#undef private
#include "../ConvertPart.h"
#include <fstream>
static std::wstring U2W(const std::string& s) { int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0); std::wstring w(n, L'\0'); if (n) MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n); return w; }
static std::string W2U(const std::wstring& w) { int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr); std::string s(n, '\0'); if (n) WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr); return s; }
using Row = std::vector<std::wstring>;
static std::vector<Row> Read(const wchar_t* file) {
    std::vector<Row> rows; std::ifstream in(file, std::ios::binary); std::string l;
    while (std::getline(in, l)) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        const std::wstring w = U2W(l); Row r; size_t p = 0;
        for (size_t q; (q = w.find(L'\t', p)) != std::wstring::npos; p = q + 1) r.push_back(w.substr(p, q - p));
        r.push_back(w.substr(p));
        if (r.size() >= 3) rows.push_back(std::move(r));
    }
    return rows;
}
static bool gMs = false;

// ---- text: the calls of TextService::StartClauseConversion
static void Text(DictionaryEngine& eng, const std::vector<Row>& rows, std::ofstream& out) {
    for (const auto& r : rows) {
        const std::wstring& raw = r[0]; std::wstring reading = r[1], canon, exact, text, cuts;
        if (reading == L"*") { std::wstring buf; RomajiConverter().RebuildFromRaw(raw, reading, buf); RomajiConverter().FlushPendingN(buf, reading); }
#ifdef V1210
        const auto mixed = [&] { return eng.TryMixedSentenceConvert(raw, gMs, canon, exact, false); };
#else
        const auto mixed = [&] { return eng.TryMixedSentenceConvert(raw, gMs, canon, exact); };
#endif
        if (eng.IsLikelyEnglish(raw) || mixed() || eng.HasUserWord(reading, raw)) { // one clause
            const auto c = eng.Convert(reading, raw, gMs, true, 9, true, false, true, true, L"");
            text = c.empty() ? reading : c[0].text; cuts = L"(one)";
        } else {
            std::wstring ctx;
            size_t pos = 0;
            for (const auto& s : eng.SegmentIntoClauses(reading, gMs)) { const auto c = ConvertPart(eng, pos++, s, gMs, 9, true, false, true, true, ctx); ctx = c.empty() ? s : c[0].text; text += ctx; cuts += (cuts.empty() ? L"" : L"|") + s; }
        }
        out << W2U(text) << "\t" << W2U(cuts) << "\n";
    }
}

// ---- personal learning
struct Clause { std::wstring reading; std::vector<CandidateItem> c; size_t sel = 0; };
static std::vector<Clause> Sentence(DictionaryEngine& eng, const std::wstring& reading, bool learn) {
    std::vector<Clause> v; std::wstring ctx;
    if (learn) eng.ReloadLearningIfChanged();
    for (const auto& s : eng.SegmentIntoClauses(reading, gMs)) {
        Clause c; c.reading = s; c.c = ConvertPart(eng, v.size(), s, gMs, 9, true, learn, true, true, ctx);
        ctx = c.c.empty() ? s : c.c[0].text;
        if (c.c.empty()) { CandidateItem r; r.text = s; c.c.push_back(r); }
        v.push_back(std::move(c));
    }
    return v;
}
static std::wstring Shown(const std::vector<Clause>& v) { std::wstring t; for (const auto& c : v) t += c.c[c.sel].text; return t; }
static bool Pick(std::vector<Clause>& v, size_t k, const std::wstring& want, size_t at) { // the candidates that give the expected text
    if (k == v.size()) return at == want.size();
    for (size_t i = 0; i < v[k].c.size(); ++i) {
        const auto& t = v[k].c[i].text;
        if (want.compare(at, t.size(), t) == 0) { v[k].sel = i; if (Pick(v, k + 1, want, at + t.size())) return true; }
    }
    return false;
}
static void Commit(DictionaryEngine& eng, const std::vector<Clause>& v, std::wstring& prev) { // TextService::DoCommitComposition
    for (const auto& c : v) {
        const std::wstring& t = c.c[c.sel].text;
        if (!c.c[c.sel].isAutoCorrected) {
#ifdef V1210
            eng.RecordLearning(c.reading, t, prev, c.sel ? c.c[0].text : L"");
#else
            if (DictionaryEngine::IsSafeToLearn(c.reading, t)) eng.RecordLearning(c.reading, t, prev);
#endif
        }
        prev = t;
    }
}
static void Learn(DictionaryEngine& eng, const std::vector<Row>& rows, std::ofstream& out, bool learn, const wchar_t* typed, bool careful) {
    if (typed && learn) {
        size_t done = 0, corrected = 0, given = 0; std::wstring prev;
        for (const auto& r : Read(typed)) {
            if (r[0].compare(0, 7, L"holdout") == 0) continue;
            ++done;
            auto v = Sentence(eng, r[1], true);
            if (careful) {
                std::vector<std::wstring> want; for (size_t p = 0, q; p <= r[2].size(); p = q + 4) { q = std::min(r[2].find(L" || ", p), r[2].size()); want.push_back(r[2].substr(p, q - p)); }
                if (std::find(want.begin(), want.end(), Shown(v)) == want.end()) {
                    bool ok = false;
                    for (const auto& w : want) { for (auto& c : v) c.sel = 0; if ((ok = Pick(v, 0, w, 0))) break; }
                    if (!ok) { ++given; prev.clear(); continue; } // (cut another way or typed again: nothing learned)
                    ++corrected;
                }
            }
            Commit(eng, v, prev);
        }
        printf("%zu %zu %zu\n", done, corrected, given);
    }
    for (const auto& r : rows) out << W2U(r[0]) << "\t" << W2U(r[1]) << "\t" << W2U(r[2]) << "\t" << W2U(Shown(Sentence(eng, r[1], learn))) << "\n";
}
static void Scenarios(DictionaryEngine& eng, const std::vector<Row>& rows, std::ofstream& out) {
    for (const auto& r : rows) {
        if (r.size() < 5) continue;
        DeleteFileW(SettingsManager::GetLearningPath().c_str()); DeleteFileW(SettingsManager::GetBigramLearningPath().c_str());
        eng._learningStats.clear(); eng._learningDict.clear(); eng._bigramLearn.clear(); eng._lastLearnWrite = {}; eng._lastBigramWrite = {};
#ifdef V1210
        eng._bigramChosen.clear(); eng._prefsDirty = true;
#endif
        const std::wstring without = Shown(Sentence(eng, r[3], true));
        auto v = Sentence(eng, r[1], true);
        const char* what = Shown(v) == r[2] ? "right" : Pick(v, 0, r[2], 0) ? "chosen" : "not in list";
        std::wstring chosen, prev;
        if (*what != 'n') { for (const auto& c : v) if (c.sel) chosen += c.reading + L":" + c.c[0].text + L">" + c.c[c.sel].text + L" "; Commit(eng, v, prev); }
        out << W2U(r[0]) << "\t" << what << "\t" << W2U(r[4]) << "\t" << W2U(without) << "\t" << W2U(Shown(Sentence(eng, r[3], true))) << "\t" << W2U(chosen) << "\n";
    }
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 6) return 2;
    gMs = argv[4][0] == L'1'; const std::wstring what = argv[5];
    std::wstring dir = argv[1]; if (dir.back() != L'\\') dir += L'\\';
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    DictionaryEngine eng;
    eng.OpenMappedDictsFromPaths(dir + L"addy_dict.bin", dir + L"addy_en.bin", dir + L"addy_net.bin", dir + L"addy_extra.bin", dir + L"addy_lm.bin", dir + L"addy_stat.bin");
#ifdef V1210
    if (const wchar_t* tune = _wgetenv(L"ADDY_TUNE")) { // "learn1210=0;mix1210=0"
        const std::wstring t(tune);
        for (size_t p = 0, q; p < t.size(); p = q + 1) {
            q = std::min(t.find(L';', p), t.size());
            const std::wstring kv = t.substr(p, q - p); const size_t eq = kv.find(L'=');
            if (eq != std::wstring::npos) eng.SetTuneByName(kv.substr(0, eq), _wtoi(kv.c_str() + eq + 1));
        }
    }
#endif
    const auto rows = Read(argv[2]);
    std::ofstream out(argv[3], std::ios::binary);
    if (what == L"text") Text(eng, rows, out);
    else if (what == L"learn" && argc > 6) Learn(eng, rows, out, argv[6][0] == L'1', argc > 8 ? argv[7] : nullptr, argc > 8 && argv[8][0] == L'1');
    else if (what == L"scenarios" && _wgetenv(L"ADDY_DATA")) Scenarios(eng, rows, out);
    else return 2;
    return 0;
}
