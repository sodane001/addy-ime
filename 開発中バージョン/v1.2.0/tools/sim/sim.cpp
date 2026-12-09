// Addy IME virtual-typing simulator.
// Replays each sentence as raw romaji keystrokes through RomajiConverter (like TextService::OnKeyDown),
// then reproduces TextService::StartClauseConversion (Space key) exactly and records the committed text
// (= concatenation of every clause's #1 candidate), plus each clause's top candidates for analysis.
#define private public
#include "Dictionary.h"
#undef private
#include <fstream>
#include <chrono>

static std::wstring U2W(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0'); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n); return w;
}
static std::string W2U(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0'); WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr); return s;
}
static std::vector<std::wstring> SplitTab(const std::wstring& s) {
    std::vector<std::wstring> v; size_t p = 0;
    while (true) { size_t q = s.find(L'\t', p); v.push_back(s.substr(p, q == std::wstring::npos ? q : q - p)); if (q == std::wstring::npos) break; p = q + 1; }
    return v;
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 4) { fwprintf(stderr, L"usage: sim <dictDir> <in.tsv romaji\\treading\\texpected> <out.tsv> [useMsIme=1]\n"); return 2; }
    std::wstring dir = argv[1]; if (dir.back() != L'\\') dir += L'\\';
    bool useMsIme = (argc >= 5) ? (_wtoi(argv[4]) != 0) : true;
    int msMode = (argc >= 6) ? _wtoi(argv[5]) : 0; // 1 = MS-IME whole sentence, 2 = MS-IME per clause
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    DictionaryEngine eng;
    eng.OpenMappedDictsFromPaths(dir + L"addy_dict.bin", dir + L"addy_en.bin", dir + L"addy_net.bin",
                                 dir + L"addy_extra.bin", dir + L"addy_lm.bin");
    RomajiConverter romaji;

    // Default settings (Settings.h): maxCandidates=9, useMsImeFallback, autoEnglishMix, autoCorrectTypo,
    // enablePrediction, enableDynamicConvert = true. Learning OFF => behaves like a fresh install.
    const int maxC = 9; const bool autoEn = true, typo = true, learn = false, pred = true, dyn = true;

    std::ifstream in(argv[2], std::ios::binary);
    std::ofstream out(argv[3], std::ios::binary);
    std::string ln; size_t n = 0, kanaMismatch = 0; double totalMs = 0;
    while (std::getline(in, ln)) {
        if (!ln.empty() && ln.back() == '\r') ln.pop_back();
        if (ln.empty()) continue;
        auto cols = SplitTab(U2W(ln));
        if (cols.size() < 3) continue;
        const std::wstring& raw = cols[0];
        const std::wstring& wantKana = cols[1];

        // --- keystrokes ---
        std::wstring kana, buf;
        for (wchar_t c : raw) romaji.Feed(c, buf, kana, L"jp", false);
        romaji.FlushPendingN(buf, kana);
        if (kana != wantKana) ++kanaMismatch;

        // --- Space: StartClauseConversion ---
        auto t0 = std::chrono::high_resolution_clock::now();
        std::wstring mathProbe, unitLbl, mixC, mixE;
        bool isMath = DictionaryEngine::TryEvaluateUnitOrRadix(raw, mathProbe, unitLbl) ||
                      DictionaryEngine::TryEvaluateMathExpr(raw, mathProbe);
        bool isMixed = !isMath && autoEn && eng.TryMixedSentenceConvert(raw, useMsIme, mixC, mixE);
        std::wstring committed, clauses, cands, path;
        if (msMode) {
            path = L"msime";
            auto msTop = [&](const std::wstring& r) { std::wstring o; eng.QueryMsIme(r, [&](const std::wstring& x, const std::wstring&) { if (o.empty()) o = x; }); return o.empty() ? r : o; };
            if (msMode == 1) { committed = msTop(kana); clauses = kana; }
            else { auto segs = eng.SegmentIntoClauses(kana, true); for (size_t si = 0; si < segs.size(); ++si) { committed += msTop(segs[si]); if (si) clauses += L"|"; clauses += segs[si]; } }
        } else if (isMath || (autoEn && (eng.IsLikelyEnglish(raw) || isMixed)) || eng.HasUserWord(kana, raw)) {
            path = isMath ? L"math" : (isMixed ? L"mixed" : L"single");
            auto c = eng.Convert(kana, raw, useMsIme, autoEn, maxC, typo, learn, pred, dyn, L"");
            committed = c.empty() ? kana : c[0].text;
            clauses = kana;
            for (size_t k = 0; k < c.size() && k < 5; ++k) { if (k) cands += L"/"; cands += c[k].text; if (k < 2) cands += L"{" + c[k].annotation + L"}"; }
        } else {
            path = L"clauses";
            auto segs = eng.SegmentIntoClauses(kana, useMsIme);
            std::wstring ctx;
            for (size_t si = 0; si < segs.size(); ++si) {
                auto c = eng.Convert(segs[si], segs[si], useMsIme, false, maxC, typo, learn, pred, dyn, ctx);
                std::wstring top = c.empty() ? segs[si] : c[0].text;
                if (!c.empty()) ctx = c[0].text;
                committed += top;
                if (si) { clauses += L"|"; cands += L" || "; }
                clauses += segs[si];
                for (size_t k = 0; k < c.size() && k < 5; ++k) { if (k) cands += L"/"; cands += c[k].text; if (k < 2) cands += L"{" + c[k].annotation + L"}"; }
            }
        }
        auto t1 = std::chrono::high_resolution_clock::now();
        totalMs += std::chrono::duration<double, std::milli>(t1 - t0).count();
        ++n;
        out << W2U(raw) << "\t" << W2U(kana) << "\t" << W2U(cols[2]) << "\t" << W2U(committed) << "\t"
            << W2U(path) << "\t" << W2U(clauses) << "\t" << W2U(cands) << "\n";
    }
    printf("sentences=%zu kana_mismatch=%zu avg_space_ms=%.3f msime=%d\n", n, kanaMismatch, n ? totalMs / n : 0.0, useMsIme ? 1 : 0);
    return 0;
}
