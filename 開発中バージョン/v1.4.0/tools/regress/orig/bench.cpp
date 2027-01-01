// Addy IME regression + latency harness (compiled separately against pre.12 and pre.13 headers)
#include "Dictionary.h"
#include <fstream>
#include <sstream>
#include <chrono>

static std::wstring Utf8ToW(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}
static std::string WToUtf8(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 4) { fwprintf(stderr, L"usage: bench <dictDir> <corpus.txt> <out.tsv> [reps]\n"); return 2; }
    std::wstring dir = argv[1];
    if (dir.back() != L'\\') dir += L'\\';
    int reps = (argc >= 5) ? _wtoi(argv[4]) : 5;

    DictionaryEngine eng;
    auto t0 = std::chrono::high_resolution_clock::now();
    eng.OpenMappedDictsFromPaths(dir + L"addy_dict.bin", dir + L"addy_en.bin", dir + L"addy_net.bin",
                                 dir + L"addy_extra.bin", dir + L"addy_lm.bin");
    auto t1 = std::chrono::high_resolution_clock::now();

    std::ifstream in(argv[2], std::ios::binary);
    std::vector<std::wstring> lines;
    std::string ln;
    while (std::getline(in, ln)) {
        if (!ln.empty() && ln.back() == '\r') ln.pop_back();
        if (ln.size() >= 3 && (unsigned char)ln[0] == 0xEF) ln = ln.substr(3);
        if (ln.empty() || ln[0] == '#') continue;
        lines.push_back(Utf8ToW(ln));
    }

    std::ofstream out(argv[3], std::ios::binary);
    // Warm-up + output capture
    for (const auto& r : lines) {
        // (a) whole-sentence span conversion (Viterbi)
        std::wstring span = eng.ConvertJpSpanSmart(r, false);
        // (b) single-shot Convert top-3 (as OP_CONVERT, learning off)
        auto c = eng.Convert(r, r, false, false, 9, true, false, true, false, L"");
        // (c) segment + per-clause convert (as OP_SEGMENT_AND_CONVERT)
        auto segs = eng.SegmentIntoClauses(r, false);
        std::wstring segJoined, ctx;
        for (const auto& s : segs) {
            auto sc = eng.Convert(s, s, false, false, 9, true, false, true, false, ctx);
            std::wstring top = sc.empty() ? s : sc[0].text;
            ctx = top;
            segJoined += top;
            segJoined += L"|";
        }
        std::wstring top3;
        for (size_t k = 0; k < c.size() && k < 3; ++k) { if (k) top3 += L" / "; top3 += c[k].text; }
        out << WToUtf8(r) << "\t" << WToUtf8(span) << "\t" << WToUtf8(top3) << "\t" << WToUtf8(segJoined) << "\n";
    }

    // Timed loops
    double tSpan = 0, tConv = 0, tSeg = 0;
    for (int rep = 0; rep < reps; ++rep) {
        for (const auto& r : lines) {
            auto a = std::chrono::high_resolution_clock::now();
            volatile auto s = eng.ConvertJpSpanSmart(r, false).size();
            auto b = std::chrono::high_resolution_clock::now();
            volatile auto c = eng.Convert(r, r, false, false, 9, true, false, true, false, L"").size();
            auto d = std::chrono::high_resolution_clock::now();
            auto segs = eng.SegmentIntoClauses(r, false);
            std::wstring ctx;
            for (const auto& sg : segs) {
                auto sc = eng.Convert(sg, sg, false, false, 9, true, false, true, false, ctx);
                if (!sc.empty()) ctx = sc[0].text;
            }
            auto e = std::chrono::high_resolution_clock::now();
            tSpan += std::chrono::duration<double, std::milli>(b - a).count();
            tConv += std::chrono::duration<double, std::milli>(d - b).count();
            tSeg += std::chrono::duration<double, std::milli>(e - d).count();
            (void)s; (void)c;
        }
    }
    double nCalls = (double)lines.size() * reps;
    printf("open_ms=%.2f items=%zu builtin_words=%zu\n",
           std::chrono::duration<double, std::milli>(t1 - t0).count(), lines.size(), eng.GetTotalBuiltInWordCount());
    printf("avg_ms span=%.4f convert=%.4f seg+convert=%.4f\n", tSpan / nCalls, tConv / nCalls, tSeg / nCalls);
    return 0;
}
