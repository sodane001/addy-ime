// Types every sentence key by key and runs the live preview after every key, as TextService::RunAutoConvertNow does (input.py keys).
//   typist <dict folder> <in.tsv: romaji, reading, expected> <every nth sentence> <show 0|1> [1 = after the sentence before] [1 = with the
//          learning data in ADDY_DATA] [1 = with MS-IME]
// Prints how often something threw (it would end the engine), how long a key takes, and how often the preview shows more than was
// typed (a prediction as the first candidate).
#include <windows.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <fstream>
#include <map>
#include <stdexcept>
#include <shlobj.h>
#if !__has_include("LearnedPrefs.h")
#define OLD // before v1.2.10
#endif
static HRESULT WINAPI SimFolder(HWND h, int id, HANDLE t, DWORD f, wchar_t* out) { // personal files: only below ADDY_DATA, never the user's own
    if ((id & 0xff) == CSIDL_LOCAL_APPDATA) { const wchar_t* d = _wgetenv(L"ADDY_DATA"); if (!d) return E_FAIL; wcscpy(out, d); return S_OK; }
    return SHGetFolderPathW(h, id, t, f, out);
}
#define SHGetFolderPathW SimFolder
#include "Dictionary.h"
#include "../ConvertPart.h"
static std::string U(const std::wstring& w) { return SettingsManager::WideToUtf8(w); }
static double Now() { LARGE_INTEGER f, c; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&c); return 1e3 * c.QuadPart / f.QuadPart; }
int wmain(int argc, wchar_t** argv) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    DictionaryEngine d; std::wstring dir = argv[1]; dir += L"\\"; const int nth = _wtoi(argv[3]); const bool show = _wtoi(argv[4]) != 0, after = argc > 5 && _wtoi(argv[5]), learn = argc > 6 && _wtoi(argv[6]), ms = argc > 7 && _wtoi(argv[7]);
    d.OpenMappedDictsFromPaths(dir + L"addy_dict.bin", dir + L"addy_en.bin", dir + L"addy_net.bin", dir + L"addy_extra.bin", dir + L"addy_lm.bin", dir + L"addy_stat.bin");
    std::ifstream in(argv[2]); std::string l; std::vector<std::array<std::wstring, 3>> rs; int line = 0;
    while (std::getline(in, l)) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        std::vector<std::string> c; size_t p = 0; for (size_t q; (q = l.find('\t', p)) != std::string::npos; p = q + 1) c.push_back(l.substr(p, q - p)); c.push_back(l.substr(p));
        if (c.size() < 3 || line++ % nth) continue;
        rs.push_back({ SettingsManager::Utf8ToWide(c[0]), SettingsManager::Utf8ToWide(c[1]), SettingsManager::Utf8ToWide(c[2]) });
    }
    RomajiConverter romaji; std::vector<double> t; size_t bad = 0, pred = 0, clauseMode = 0; std::map<std::string, int> what; std::wstring last;
    for (const auto& s : rs) {
        std::wstring raw, buf, kana;
        for (const wchar_t ch : s[0]) {
            bool half = false; try { half = (ch == L'.' || ch == L',') && d.IsLikelyEnglish(raw); } catch (...) {}
            raw += ch; romaji.Feed(ch, buf, kana, L"jp", half);
            const double t0 = Now(); std::wstring shown; bool longer = false;
            try {
                const bool en = d.IsLikelyEnglish(raw), user = d.HasUserWord(kana, raw); std::wstring a, b;
                const bool math = DictionaryEngine::TryEvaluateUnitOrRadix(raw, a, b) || DictionaryEngine::TryEvaluateMathExpr(raw, a);
#ifdef OLD
                const bool mixed = !math && d.TryMixedSentenceConvert(raw, ms, a, b);
                bool any = true; for (const wchar_t c : kana) if (c >= L'0' && c <= L'9') any = false;
#else
                const bool mixed = !math && d.TryMixedSentenceConvert(raw, ms, a, b, learn);
                bool any = false; for (const wchar_t c : kana) if (c >= 0x3041 && c <= 0x30FF) any = true;
#endif
                bool done = false;
                if (!en && !user && !math && !mixed && buf.empty() && kana.size() >= 2 && any) {
#ifndef OLD
                    d.leftText = after ? last : L"";
#endif
                    std::wstring prev = after ? last : L""; const auto segs = d.SegmentIntoClauses(kana, ms);
                    for (size_t i = 0; i < segs.size(); ++i) { const auto& x = segs[i]; auto c = ConvertPart(d, i, x, ms, 9, true, learn, true, true, prev); prev = c.empty() ? x : c[0].text; shown += prev + L"|"; longer |= !c.empty() && c[0].annotation.compare(0, 2, L"予測") == 0; }
#ifndef OLD
                    d.leftText.clear();
#endif
                    done = segs.size() >= 2; clauseMode += done;
                }
                if (!done && (math || mixed || en || user || (buf.empty() && kana.size() >= 2) || raw.size() >= 4)) {
                    std::wstring q = kana; if (!buf.empty() && !en) q += buf == L"n" ? L"ん" : buf;
                    auto c = d.Convert(q, raw, ms, true, 9, true, learn, true, true, after ? last : L""); shown = c.empty() ? L"" : c[0].text; longer = !c.empty() && c[0].annotation.compare(0, 2, L"予測") == 0;
                }
            } catch (const std::exception& e) {
                ++bad; if (show) printf("threw\t%s\t%s\t%s\n", U(raw).c_str(), U(kana + buf).c_str(), e.what());
#ifndef OLD
                d.leftText.clear();
#endif
            }
            t.push_back(Now() - t0);
            if (longer) { ++pred; ++what[U(kana + buf) + " -> " + U(shown)]; }
        }
        last = s[2];
    }
    double sum = 0; for (double x : t) sum += x;
    std::sort(t.begin(), t.end());
    printf("%zu keys, %zu threw, prediction shown %zu, clause bar %zu | ms per key: mean %.2f median %.2f 95%% %.2f 99%% %.2f longest %.1f\n", t.size(), bad, pred, clauseMode, sum / t.size(), t[t.size() / 2], t[t.size() * 95 / 100], t[t.size() * 99 / 100], t.back());
    if (show) { std::vector<std::pair<int, std::string>> v; for (auto& x : what) v.push_back({ -x.second, x.first }); std::sort(v.begin(), v.end()); for (size_t i = 0; i < v.size() && i < 25; ++i) printf("%5d %s\n", -v[i].first, v[i].second.c_str()); }
}
