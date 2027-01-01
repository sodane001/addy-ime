// Addy IME legacy regression harness (v1.2.1). MS-IME OFF, learning OFF, personal data (user dictionary,
// candidate preferences, learning files under %LOCALAPPDATA%\AddyIME) is never loaded, so the output depends
// only on the sources and the dictionaries in <dictDir>.
//
//   regress <dictDir> <useStat 0|1> <in.tsv> <out.tsv> [reps=1]
//
// in.tsv  : romaji \t reading \t expected \t category \t prevCtx \t mode      (make_inputs.py)
//           mode: top = Convert #1 must equal expected, any = any candidate, top0 = like top but the single-shot
//           Convert runs with dynamic (date/time) candidates off, as the old bench.cpp did.
// out.tsv : reading \t expected \t space \t spaceHit \t path \t clauses \t top3 \t convHit \t span \t spanHit
//           space   = what the Space key commits: same code path as tools/sim/sim.cpp (math / mixed / English /
//                     user-word -> one Convert, otherwise SegmentIntoClauses + per-clause Convert #1)
//           top3    = first three candidates of ONE Convert(reading) call (the pre.11/pre.12 tests' criterion)
//           span    = ConvertJpSpanSmart(reading, false)  (the criterion of the 77-sentence collision test)
//           *Hit    = 1 / 0, or - when the line has no expected text
//
// useStat = 0 opens the dictionaries WITHOUT addy_stat.bin -> must reproduce v1.2.0 exactly.
// Build with -DREGRESS_V120 against the pristine v1.2.0 headers to produce the baseline.
#include "../IsolatedTest.h"
#define private public
#include "Dictionary.h"
#undef private
#undef SHGetFolderPathW
#include "../ConvertPart.h"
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

// Pretend the personal data files were checked just now: ReloadUserDictIfChanged / ReloadCandPrefsIfChanged /
// ReloadLearningIfChanged return early (they re-check at most every 500 ms), so nothing personal is ever read.
static void Isolate(DictionaryEngine& eng) {
    ULONGLONG t = GetTickCount64();
    if (t == 0) t = 1;
    eng._lastUserCheckTick = t;
    eng._lastPrefCheckTick = t;
    eng._lastLearnCheckTick = t;
}

struct Item { std::wstring raw, reading, expected, cat, prev, mode; };

// Exactly tools/sim/sim.cpp's Space-key path with useMsIme = false and default settings.
static std::wstring SpacePath(DictionaryEngine& eng, const Item& it, std::wstring& path, std::wstring& clauses) {
    const int maxC = 9; const bool useMsIme = false, autoEn = true, typo = true, learn = false, pred = true, dyn = true;
    const std::wstring& raw = it.raw;
    const std::wstring& kana = it.reading;
    path.clear(); clauses.clear();
    Isolate(eng);
    std::wstring mathProbe, unitLbl, mixC, mixE;
    bool isMath = DictionaryEngine::TryEvaluateUnitOrRadix(raw, mathProbe, unitLbl) ||
                  DictionaryEngine::TryEvaluateMathExpr(raw, mathProbe);
    bool isMixed = !isMath && autoEn && eng.TryMixedSentenceConvert(raw, useMsIme, mixC, mixE);
    std::wstring committed;
    if (isMath || (autoEn && (eng.IsLikelyEnglish(raw) || isMixed)) || eng.HasUserWord(kana, raw)) {
        path = isMath ? L"math" : (isMixed ? L"mixed" : L"single");
        Isolate(eng);
        auto c = eng.Convert(kana, raw, useMsIme, autoEn, maxC, typo, learn, pred, dyn, L"");
        committed = c.empty() ? kana : c[0].text;
        clauses = kana;
    } else {
        path = L"clauses";
        Isolate(eng);
        auto segs = eng.SegmentIntoClauses(kana, useMsIme);
        std::wstring ctx;
        for (size_t si = 0; si < segs.size(); ++si) {
            Isolate(eng);
            auto c = ConvertPart(eng, si, segs[si], useMsIme, maxC, typo, learn, pred, dyn, ctx);
            std::wstring top = c.empty() ? segs[si] : c[0].text;
            if (!c.empty()) ctx = c[0].text;
            committed += top;
            if (si) clauses += L"|";
            clauses += segs[si];
        }
    }
    return committed;
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 5) { fwprintf(stderr, L"usage: regress <dictDir> <useStat 0|1> <in.tsv> <out.tsv> [reps=1]\n"); return 2; }
    std::wstring dir = argv[1]; if (dir.back() != L'\\') dir += L'\\';
    const bool useStat = _wtoi(argv[2]) != 0;
    const int reps = (argc >= 6) ? std::max(1, _wtoi(argv[5])) : 1;
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    DictionaryEngine eng;
    Isolate(eng);
    bool statLoaded = false;
#ifdef REGRESS_V120
    eng.OpenMappedDictsFromPaths(dir + L"addy_dict.bin", dir + L"addy_en.bin", dir + L"addy_net.bin",
                                 dir + L"addy_extra.bin", dir + L"addy_lm.bin");
    if (useStat) { fwprintf(stderr, L"this is the v1.2.0 baseline build: useStat must be 0\n"); return 2; }
#else
    eng.OpenMappedDictsFromPaths(dir + L"addy_dict.bin", dir + L"addy_en.bin", dir + L"addy_net.bin",
                                 dir + L"addy_extra.bin", dir + L"addy_lm.bin",
                                 useStat ? dir + L"addy_stat.bin" : std::wstring());
    statLoaded = eng.HasStatModel();
    // Tuning experiments without a rebuild: set ADDY_TUNE="<overrideMarginAddy>,<swapExtraMargin>,<addyFilters 0|1>".
    if (const wchar_t* tune = _wgetenv(L"ADDY_TUNE")) {
        int a = 0, b = 0, c = 0, d = 0, e = 0;
        const int n = swscanf(tune, L"%d,%d,%d,%d,%d", &a, &b, &c, &d, &e);
        if (n >= 1) eng.statTuning.overrideMarginAddy = a;
        if (n >= 2) eng.statTuning.swapExtraMargin = b;
        if (n >= 3) eng.statTuning.addyFilters = c != 0;
        if (n >= 4) eng.statTuning.lockContextWords = d;
        if (n >= 5) eng.statTuning.singleWordPolicy = e;
    }
    if (useStat && !statLoaded) { fwprintf(stderr, L"addy_stat.bin could not be loaded from the dictionary folder\n"); return 3; }
    if (!useStat && statLoaded) { fwprintf(stderr, L"internal error: stat model loaded with useStat=0\n"); return 3; }
#endif
    if (!eng._mappedJp.IsOpen() || !eng._mappedLm.IsOpen()) { fwprintf(stderr, L"dictionaries not found\n"); return 3; }

    std::vector<Item> items;
    {
        std::ifstream in(argv[3], std::ios::binary);
        if (!in) { fwprintf(stderr, L"cannot open input\n"); return 2; }
        std::string ln;
        while (std::getline(in, ln)) {
            if (!ln.empty() && ln.back() == '\r') ln.pop_back();
            if (ln.empty()) continue;
            auto c = SplitTab(U2W(ln));
            if (c.size() < 2) continue;
            c.resize(6);
            Item it; it.raw = c[0]; it.reading = c[1]; it.expected = c[2]; it.cat = c[3]; it.prev = c[4];
            it.mode = c[5].empty() ? L"top" : c[5];
            items.push_back(std::move(it));
        }
    }

    std::ofstream out(argv[4], std::ios::binary);
    if (!out) { fwprintf(stderr, L"cannot open output\n"); return 2; }
    RomajiConverter romaji;
    size_t kanaMismatch = 0, nExp = 0, okSpace = 0, okConv = 0, okSpan = 0;
    double msSpace = 0, msConv = 0;
    for (const auto& it : items) {
        // Does typing the romaji really give this reading? (informational; conversion always uses the reading column)
        {
            std::wstring kana, buf;
            for (wchar_t c : it.raw) romaji.Feed(c, buf, kana, L"jp", false);
            romaji.FlushPendingN(buf, kana);
            if (kana != it.reading) ++kanaMismatch;
        }
        // Sentence-context hints of the previous line must not leak into this line's single-shot calls.
        eng._clauseHints.clear();
        eng._clauseList.clear();

        // (1) one Convert() call: the pre.11 / pre.12 tests' criterion
        Isolate(eng);
        auto t0 = std::chrono::high_resolution_clock::now();
        auto cands = eng.Convert(it.reading, it.raw, false, false, 9, true, false, true, it.mode != L"top0", it.prev);
        auto t1 = std::chrono::high_resolution_clock::now();
        msConv += std::chrono::duration<double, std::milli>(t1 - t0).count();
        std::wstring top3;
        for (size_t k = 0; k < cands.size() && k < 3; ++k) { if (k) top3 += L" / "; top3 += cands[k].text; }
        bool convHit = false;
        if (it.mode == L"any") { for (const auto& c : cands) if (c.text == it.expected) { convHit = true; break; } }
        else convHit = !cands.empty() && cands[0].text == it.expected;

        // (2) whole-span conversion: the 77-sentence collision test's criterion
        Isolate(eng);
        std::wstring span = eng.ConvertJpSpanSmart(it.reading, false);

        // (3) the Space key
        std::wstring path, clauses;
        auto t2 = std::chrono::high_resolution_clock::now();
        std::wstring space = SpacePath(eng, it, path, clauses);
        auto t3 = std::chrono::high_resolution_clock::now();
        msSpace += std::chrono::duration<double, std::milli>(t3 - t2).count();

        const bool hasExp = !it.expected.empty();
        const bool spaceHit = hasExp && space == it.expected, spanHit = hasExp && span == it.expected;
        if (hasExp) { ++nExp; okSpace += spaceHit; okConv += convHit; okSpan += spanHit; }
        auto flag = [&](bool b) { return hasExp ? (b ? "1" : "0") : "-"; };
        out << W2U(it.reading) << "\t" << W2U(it.expected) << "\t" << W2U(space) << "\t" << flag(spaceHit) << "\t"
            << W2U(path) << "\t" << W2U(clauses) << "\t" << W2U(top3) << "\t" << flag(convHit) << "\t"
            << W2U(span) << "\t" << flag(spanHit) << "\n";
    }
    // Timing: the output pass above is cold (it page-faults the memory-mapped dictionaries in), so with reps > 1
    // only the following warm passes are reported.
    size_t calls = items.size();
    if (reps > 1) {
        msSpace = 0; msConv = 0; calls = 0;
        for (int rep = 1; rep < reps; ++rep) {
            for (const auto& it : items) {
                eng._clauseHints.clear();
                eng._clauseList.clear();
                Isolate(eng);
                auto t0 = std::chrono::high_resolution_clock::now();
                volatile size_t n1 = eng.Convert(it.reading, it.raw, false, false, 9, true, false, true, it.mode != L"top0", it.prev).size();
                auto t1 = std::chrono::high_resolution_clock::now();
                std::wstring path, clauses;
                volatile size_t n2 = SpacePath(eng, it, path, clauses).size();
                auto t2 = std::chrono::high_resolution_clock::now();
                (void)n1; (void)n2;
                msConv += std::chrono::duration<double, std::milli>(t1 - t0).count();
                msSpace += std::chrono::duration<double, std::milli>(t2 - t1).count();
                ++calls;
            }
        }
    }
    const double n = calls ? (double)calls : 1.0;
    // isolated=1: no user dictionary / learning / candidate-preference entry was ever loaded during the run.
    const bool isolated = eng._userDict.empty() && eng._learningDict.empty() && eng._candPrefs.empty();
    printf("items=%zu stat=%d expected=%zu pass_space=%zu pass_convert=%zu pass_span=%zu kana_mismatch=%zu "
           "avg_space_ms=%.4f avg_convert_ms=%.4f timing=%s isolated=%d\n",
           items.size(), statLoaded ? 1 : 0, nExp, okSpace, okConv, okSpan, kanaMismatch,
           msSpace / n, msConv / n, reps > 1 ? "warm" : "cold", isolated ? 1 : 0);
    return isolated ? 0 : 4;
}
