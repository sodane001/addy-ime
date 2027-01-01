// Addy IME virtual-typing simulator.
// Replays each sentence as raw romaji keystrokes through RomajiConverter (like TextService::OnKeyDown),
// then reproduces TextService::StartClauseConversion (Space key) exactly and records the committed text
// (= concatenation of every clause's #1 candidate), plus each clause's top candidates for analysis.
#include "../IsolatedTest.h"
// Only for comparing repeated candidate lists in one test. Otherwise a
// minute rollover would change the second candidate of いま during replay.
// This clock is local to the simulator. Never set the Windows clock.
inline void WINAPI AddyReplayLocalTime(LPSYSTEMTIME t) {
    static const bool fixed=[] {
        const auto* x=_wgetenv(L"ADDY_CHECK_FIXED_TIME");
        return x && x[0]==L'1' && x[1]==L'\0';
    }();
    if (fixed) *t=SYSTEMTIME{2026,12,1,28,4,30,0,0};
    else GetLocalTime(t);
}
#define GetLocalTime AddyReplayLocalTime
#define private public
#include "Dictionary.h"
#undef private
#undef GetLocalTime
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

int wmain(int argc, wchar_t** argv) {
    if (argc < 4) { fwprintf(stderr, L"usage: sim <dictDir> <in.tsv romaji\\treading\\texpected> <out.tsv> [useMsIme=1]\n"); return 2; }
    std::wstring dir = argv[1]; if (dir.back() != L'\\') dir += L'\\';
    bool useMsIme = (argc >= 5) ? (_wtoi(argv[4]) != 0) : true;
    // 1 = MS-IME whole sentence, 2 = MS-IME per clause, 3 = statistical engine alone (v1.2.1, no Addy post-processing)
    int msMode = (argc >= 6) ? _wtoi(argv[5]) : 0;
    bool noStat = (argc >= 7) && _wtoi(argv[6]) != 0; // 1 = do not load addy_stat.bin (v1.2.0 behaviour)
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    DictionaryEngine eng;
    eng.OpenMappedDictsFromPaths(dir + L"addy_dict.bin", dir + L"addy_en.bin", dir + L"addy_net.bin",
                                 dir + L"addy_extra.bin", dir + L"addy_lm.bin",
                                 noStat ? std::wstring() : dir + L"addy_stat.bin");
    if (msMode == 3 && !eng.HasStatModel()) { fwprintf(stderr, L"addy_stat.bin not loaded\n"); return 2; }
    // Optional sweeps of the v1.2.1 integration tunables: [7] = overrideMargin, [8] = flag bits
    // (1 overrideUnreachable, 2 hintWhenMsUnknown, 4 no single-clause hint, 8 log MS/stat disagreements into column 8).
    if (argc >= 8 && argv[7][0] != L'-') eng.statTuning.overrideMargin = _wtoi(argv[7]);
    int tuneFlags = (argc >= 9) ? _wtoi(argv[8]) : -1;
    if (tuneFlags >= 0) {
        eng.statTuning.overrideUnreachable = (tuneFlags & 1) != 0;
        eng.statTuning.hintWhenMsUnknown = (tuneFlags & 2) != 0;
        eng.statTuning.singleClauseHint = (tuneFlags & 4) == 0;
        eng.statArbLogOn = (tuneFlags & 8) != 0;
        eng.statTuning.keepMsMoreKanji = (tuneFlags & 16) == 0;
        eng.statTuning.keepMsInflected = (tuneFlags & 32) == 0;
        eng.statTuning.keepMsNoDigit = (tuneFlags & 64) == 0;
        eng.statTuning.useCollocations = (tuneFlags & 128) == 0;
        eng.statTuning.addyBase = (tuneFlags & 256) == 0;
        eng.statTuning.addyFilters = (tuneFlags & 512) != 0;
        eng.statTuning.overrideUnreachableAddy = (tuneFlags & 1024) == 0;
        eng.statTuning.keepBaseDigits = (tuneFlags & 2048) == 0;
        eng.statTuning.collocationLightGuard = (tuneFlags & 4096) == 0;
        eng.statTuning.lockContextClauses = (tuneFlags & 8192) == 0;
        eng.statTuning.keepCuratedNotation = (tuneFlags & 16384) != 0;
        eng.triLogOn = (tuneFlags & 32768) != 0; // log MS-IME / Addy disagreements (T: records in column 8)
    }
    // [9] = overrideMarginAddy (MS-IME off hybrid), [10] = filterBypassMargin
    if (argc >= 10 && argv[9][0] != L'-') eng.statTuning.overrideMarginAddy = _wtoi(argv[9]);
    if (argc >= 11 && argv[10][0] != L'-') eng.statTuning.filterBypassMargin = _wtoi(argv[10]);
    if (argc >= 12 && argv[11][0] != L'-') eng.statTuning.swapExtraMargin = _wtoi(argv[11]);
    if (argc >= 13 && argv[12][0] != L'-') eng.statTuning.collocationTopic = _wtoi(argv[12]);
    if (argc >= 14 && argv[13][0] != L'-') eng.statTuning.lockContextWords = _wtoi(argv[13]);
    if (argc >= 15 && argv[14][0] != L'-') eng.statTuning.singleWordPolicy = _wtoi(argv[14]);
    // MS-IME on, three-way arbitration: [15] triMarginAgree, [16] triMarginOwn, [17] triUnreachable, [18] triFilters, [19] triTrustContext
    if (argc >= 16 && argv[15][0] != L'-') eng.statTuning.triMarginAgree = _wtoi(argv[15]);
    if (argc >= 17 && argv[16][0] != L'-') eng.statTuning.triMarginOwn = _wtoi(argv[16]);
    if (argc >= 18 && argv[17][0] != L'-') eng.statTuning.triUnreachable = _wtoi(argv[17]);
    if (argc >= 19 && argv[18][0] != L'-') eng.statTuning.triFilters = _wtoi(argv[18]);
    if (argc >= 20 && argv[19][0] != L'-') eng.statTuning.triTrustContext = _wtoi(argv[19]);
    if (argc >= 21 && argv[20][0] != L'-') eng.statTuning.triResegment = _wtoi(argv[20]); // [20] triResegment
    if (argc >= 22 && argv[21][0] != L'-') eng.statTuning.triMarginStat = _wtoi(argv[21]); // [21] triMarginStat
    if (argc >= 23 && argv[22][0] != L'-') eng.statTuning.triFilterBypass = _wtoi(argv[22]); // [22] triFilterBypass
    // v1.2.3: named switches in the environment variable ADDY_TUNE, "key=value;key=value" (integers).
    if (const wchar_t* tune = _wgetenv(L"ADDY_TUNE")) {
        std::wstring t(tune);
        size_t p = 0;
        while (p < t.size()) {
            size_t q = t.find(L';', p);
            if (q == std::wstring::npos) q = t.size();
            std::wstring kv = t.substr(p, q - p);
            p = q + 1;
            size_t eq = kv.find(L'=');
            if (eq == std::wstring::npos) continue;
            const std::wstring k = kv.substr(0, eq);
            const int v = _wtoi(kv.c_str() + eq + 1);
            auto& st = eng.statTuning;
            if (k == L"colloc.lemma") gCollocationOptions.lemma = v != 0;
            else if (k == L"colloc.relax") gCollocationOptions.relaxParticles = v != 0;
            else if (k == L"colloc.modifier") gCollocationOptions.modifier = v != 0;
            else if (k == L"colloc.star") gCollocationOptions.star = v != 0;
            else if (k == L"overrideMarginAddy") st.overrideMarginAddy = v;
            else if (k == L"triMarginAgree") st.triMarginAgree = v;
            else if (k == L"triMarginOwn") st.triMarginOwn = v;
            else if (k == L"triMarginStat") st.triMarginStat = v;
            else if (k == L"triFilterBypass") st.triFilterBypass = v;
            else if (k == L"statArbLog") eng.statArbLogOn = v != 0;
            else if (k == L"triLog") eng.triLogOn = v != 0;
            else if (k == L"passLog") eng.passLogOn = v != 0;
            else if (!eng.SetTuneByName(k, v)) fwprintf(stderr, L"unknown ADDY_TUNE key: %ls\n", k.c_str());
        }
    }
    RomajiConverter romaji;

    // Default settings (Settings.h): maxCandidates=9, useMsImeFallback, autoEnglishMix, autoCorrectTypo,
    // enablePrediction, enableDynamicConvert = true. Learning OFF => behaves like a fresh install.
    const int maxC = 9; const bool autoEn = true, typo = true, learn = false, pred = true, dyn = true;
    const bool ranks = _wgetenv(L"ADDY_CHECK_LISTS") != nullptr;

    std::ifstream in(argv[2], std::ios::binary);
    std::ofstream out(argv[3], std::ios::binary);
    std::string ln; size_t n = 0, kanaMismatch = 0; double totalMs = 0;
#ifdef ADDY_TIME_PERCENTILES
    std::vector<double> spaceLatency;
#endif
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
        std::wstring committed, clauses, cands, path, arb;
        std::vector<std::pair<size_t, std::vector<CandidateItem>>> lists;
        if (msMode == 3) {
            path = L"stat";
            StatResult sr; StatLattice lat;
            if (eng.StatDecode(kana, sr, lat, false)) {
                committed = sr.Text();
                for (size_t si = 0; si < sr.segments.size(); ++si) {
                    if (si) { clauses += L"|"; cands += L" || "; }
                    clauses += sr.segments[si].reading;
                    for (size_t wi = 0; wi < sr.segments[si].wordCount; ++wi) {
                        const auto& w = sr.words[sr.segments[si].firstWord + wi];
                        if (wi) cands += L"+";
                        cands += w.surface + L"{" + std::to_wstring(w.lid) + L"," + std::to_wstring(w.wcost) + L"}";
                    }
                }
                cands += L"  cost=" + std::to_wstring(sr.cost);
            } else { committed = kana; clauses = kana; }
        } else if (msMode) {
            path = L"msime";
            auto msTop = [&](const std::wstring& r) { std::wstring o; eng.QueryMsIme(r, [&](const std::wstring& x, const std::wstring&) { if (o.empty()) o = x; }); return o.empty() ? r : o; };
            if (msMode == 1) { committed = msTop(kana); clauses = kana; }
            else { auto segs = eng.SegmentIntoClauses(kana, true); for (size_t si = 0; si < segs.size(); ++si) { committed += msTop(segs[si]); if (si) clauses += L"|"; clauses += segs[si]; } }
        } else if (isMath || (autoEn && (eng.IsLikelyEnglish(raw) || isMixed)) || eng.HasUserWord(kana, raw)) {
            path = isMath ? L"math" : (isMixed ? L"mixed" : L"single");
            auto c = eng.Convert(kana, raw, useMsIme, autoEn, maxC, typo, learn, pred, dyn, L"");
            if (ranks && !c.empty()) lists.emplace_back(0, c);
            committed = c.empty() ? kana : c[0].text;
            clauses = kana;
            for (size_t k = 0; k < c.size() && k < 5; ++k) { if (k) cands += L"/"; cands += c[k].text; if (k < 2) cands += L"{" + c[k].annotation + L"}"; }
        } else {
            path = L"clauses";
            eng.statArbLog.clear();
            eng.triLog.clear();
            eng.passLog.clear();
            auto segs = eng.SegmentIntoClauses(kana, useMsIme);
            for (const auto& r : eng.statArbLog) {
                arb += r.reading + L"|" + r.ms + L"|" + r.stat + L"|" + std::to_wstring(r.margin) + L"|" + (r.usedStat ? L"S" : L"M") + L"|" + std::wstring(1, (wchar_t)r.kind) + L"|" + std::to_wstring(r.use) + L"|" + std::to_wstring(r.costDiff) + L"|" + std::to_wstring(r.need) + L";";
            }
            for (const auto& r : eng.triLog) {
                arb += L"T:" + r.reading + L"|" + r.ms + L"|" + r.addy + L"|" + r.stat + L"|" + std::to_wstring(r.marginMs) + L"|" + std::to_wstring(r.marginAddy) + L"|" + std::wstring(1, (wchar_t)r.why) + L"|" + (r.usedAddy ? L"A" : L"M") + L"|" + (r.addyCtx ? L"c" : L"-") + L"|" + std::to_wstring(r.use) + L"|" + std::to_wstring(r.costDiff) + L";";
            }
            std::wstring ctx;
            for (size_t si = 0; si < segs.size(); ++si) {
                auto c = ConvertPart(eng, si, segs[si], useMsIme, maxC, typo, learn, pred, dyn, ctx);
                if (ranks && !c.empty()) lists.emplace_back(committed.size(), c);
                std::wstring top = c.empty() ? segs[si] : c[0].text;
                if (!c.empty()) ctx = c[0].text;
                committed += top;
                if (si) { clauses += L"|"; cands += L" || "; }
                clauses += segs[si];
                for (size_t k = 0; k < c.size() && k < 5; ++k) { if (k) cands += L"/"; cands += c[k].text; if (k < 2) cands += L"{" + c[k].annotation + L"}"; }
                for (const auto& r : eng.passLog) // (v1.2.11: ADDY_TUNE passLog=1)
                    arb += L"P:" + std::to_wstring(si) + L"|" + r.reading + L"|" + r.pass + L"|" + r.was + L"|" + r.now + L"|" + std::to_wstring((int)r.ctx) + L"|" + std::to_wstring((int)r.own) + L"|" + std::to_wstring(r.model) + L"|" + std::to_wstring(r.odds) + L";";
                eng.passLog.clear();
            }
        }
        auto t1 = std::chrono::high_resolution_clock::now();
        const double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
        totalMs += ms;
#ifdef ADDY_TIME_PERCENTILES
        spaceLatency.push_back(ms);
#endif
        ++n;
        out << W2U(raw) << "\t" << W2U(kana) << "\t" << W2U(cols[2]) << "\t" << W2U(committed) << "\t"
            << W2U(path) << "\t" << W2U(clauses) << "\t" << W2U(cands);
        if (!arb.empty()) out << "\t" << W2U(arb);
        if (ranks) {
            // Minimum rank needed to recover an exact accepted sentence by
            // changing just one clause. Do not count a resegmentation.
            size_t best = maxC + 1;
            for (size_t p = 0; p < cols[2].size();) {
                const auto q = cols[2].find(L" || ", p);
                const auto goal = cols[2].substr(p, q - p);
                if (goal == committed) { best = 1; break; }
                for (const auto& [at, list] : lists)
                    for (size_t k = 1; k < list.size() && k + 1 < best; ++k)
                        if (std::wstring(committed).replace(at, list[0].text.size(), list[k].text) == goal) best = k + 1;
                if (q == std::wstring::npos) break;
                p = q + 4;
            }
            out << "\t@" << best;
        }
        out << "\n";
    }
    printf("sentences=%zu kana_mismatch=%zu avg_space_ms=%.3f msime=%d\n", n, kanaMismatch, n ? totalMs / n : 0.0, useMsIme ? 1 : 0);
#ifdef ADDY_TIME_PERCENTILES
    if (!n) return 3;
    std::sort(spaceLatency.begin(),spaceLatency.end());
    const auto percentile=[&](size_t p) {return spaceLatency[(n*p+99)/100-1];};
    printf("p50=%.5f p95=%.5f p99=%.5f\n",percentile(50),percentile(95),percentile(99));
#endif
    return 0;
}
