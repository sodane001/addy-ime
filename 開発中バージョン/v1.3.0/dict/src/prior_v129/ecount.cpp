// P7: segment expected sentences with the statistical model (ConstrainedCost over the whole reading) and print
// the words: set \t reading \t surface \t lid. usage: ecount <addy_stat.bin> <set> <input.tsv> [skipcatprefix]
#include "StatEngine.h"
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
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
int wmain(int argc, wchar_t** argv) {
    MappedStatDict d;
    if (argc < 4 || !d.Open(argv[1])) { fprintf(stderr, "open failed\n"); return 2; }
    std::wstring set = argv[2];
    std::wstring skip = argc > 4 ? argv[4] : L"";
    std::ifstream in(argv[3], std::ios::binary);
    std::string ln;
    size_t ok = 0, bad = 0;
    StatLattice lat;
    while (std::getline(in, ln)) {
        if (!ln.empty() && ln.back() == '\r') ln.pop_back();
        std::wstring w = U2W(ln);
        std::vector<std::wstring> c;
        size_t p = 0;
        while (true) { size_t q = w.find(L'\t', p); c.push_back(w.substr(p, q == std::wstring::npos ? q : q - p)); if (q == std::wstring::npos) break; p = q + 1; }
        if (c.size() < 3) continue;
        if (!skip.empty() && c.size() > 3 && c[3].compare(0, skip.size(), skip) == 0) continue;
        std::wstring exp = c[2];
        size_t bar = exp.find(L" || ");
        if (bar != std::wstring::npos) exp = exp.substr(0, bar);
        const std::wstring& r = c[1];
        if (!lat.Build(d, r, {})) { ++bad; continue; }
        StatResult res;
        int cc = lat.ConstrainedCost(0, r.size(), exp, &res);
        if (cc >= StatLattice::kInf) { ++bad; continue; }
        ++ok;
        for (const auto& x : res.words) {
            std::cout << W2U(set + L"/" + (c.size() > 3 ? c[3] : std::wstring())) << "\t" << W2U(r.substr(x.start, x.end - x.start)) << "\t" << W2U(x.surface) << "\t" << x.lid << "\n";
        }
    }
    fprintf(stderr, "%ls ok=%zu bad=%zu\n", set.c_str(), ok, bad);
    return 0;
}
