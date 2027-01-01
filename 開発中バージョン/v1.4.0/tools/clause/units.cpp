// Cuts sentences into the model's words and clauses, following the expected text.
// units <dict folder> <in.tsv: x \t reading \t expected> <out.tsv: per clause "reading|surface|nwords|firstLid|firstReading|firstSurface">
// Optional --reading-only: ignore labels. Output the readings of the model's
// unconstrained clauses, tab-separated, for sequential-commit evaluation.
#include "../IsolatedTest.h"
#define private public
#include "Dictionary.h"
#undef private
#undef SHGetFolderPathW
#include <fstream>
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
    if (argc < 4) return 2;
    const bool readingOnly = argc == 5 && std::wstring(argv[4]) == L"--reading-only";
    if (argc != 4 && !readingOnly) return 2;
    std::wstring dir = argv[1]; if (dir.back() != L'\\') dir += L'\\';
    MappedStatDict d;
    if (!d.Open(dir + L"addy_stat.bin")) { fwprintf(stderr, L"no model\n"); return 2; }
    std::ifstream in(argv[2], std::ios::binary);
    std::ofstream out(argv[3], std::ios::binary);
    std::string ln; size_t n = 0, miss = 0;
    while (std::getline(in, ln)) {
        if (!ln.empty() && ln.back() == '\r') ln.pop_back();
        std::wstring w = U2W(ln);
        size_t a = w.find(L'\t'); if (a == std::wstring::npos) continue;
        size_t b = w.find(L'\t', a + 1); if (b == std::wstring::npos) continue;
        size_t c = w.find(L'\t', b + 1);
        std::wstring reading = w.substr(a + 1, b - a - 1), expected = w.substr(b + 1, c == std::wstring::npos ? c : c - b - 1);
        ++n;
        StatLattice lat; StatResult best; int bestCost = StatLattice::kInf;
        if (!lat.Build(d, reading, {})) { ++miss; out << "\n"; continue; }
        if (readingOnly) {
            if (!lat.Best(best) || best.segments.empty()) { ++miss; out << "\n"; continue; }
            for (size_t i = 0; i < best.segments.size(); ++i) {
                if (i) out << "\t";
                out << W2U(best.segments[i].reading);
            }
            out << "\n";
            continue;
        }
        for (size_t p = 0; p <= expected.size();) {
            size_t q = expected.find(L" || ", p);
            std::wstring e = expected.substr(p, q == std::wstring::npos ? q : q - p);
            StatResult r; const int cost = lat.ConstrainedCost(0, reading.size(), e, &r);
            if (cost < bestCost) { bestCost = cost; best = r; }
            if (q == std::wstring::npos) break;
            p = q + 4;
        }
        if (bestCost >= StatLattice::kInf || best.segments.empty()) { ++miss; out << "\n"; continue; }
        for (size_t i = 0; i < best.segments.size(); ++i) {
            const auto& s = best.segments[i];
            if (i) out << "\t";
            out << W2U(s.reading) << "|" << W2U(s.surface) << "|" << s.wordCount;
            for (size_t k = 0; k < s.wordCount; ++k) {
                const auto& x = best.words[s.firstWord + k];
                out << "|" << W2U(reading.substr(x.start, x.end - x.start)) << "," << W2U(x.surface) << "," << x.lid;
            }
        }
        out << "\n";
    }
    printf("%zu sentences, %zu without a path\n", n, miss);
}
