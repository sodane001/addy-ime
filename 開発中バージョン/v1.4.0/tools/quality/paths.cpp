// Export the statistical decoder's choices BEFORE arbitration. Diagnostics only.
// paths.exe dict in.tsv out.tsv  (input format as in sim.cpp)
#include "../IsolatedTest.h"
#define private public
#include "Dictionary.h"
#undef private
#undef SHGetFolderPathW
#include <fstream>
#include <iomanip>
#include <set>

static std::wstring decode(const std::string& s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
    return w;
}
static std::string encode(const std::wstring& w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}
int wmain(int argc, wchar_t** argv) {
    if (argc != 4) return 1;
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const std::wstring dir = std::wstring(argv[1]) + L"\\";
    DictionaryEngine engine;
    engine.OpenMappedDictsFromPaths(dir + L"addy_dict.bin", dir + L"addy_en.bin", dir + L"addy_net.bin",
        dir + L"addy_extra.bin", dir + L"addy_lm.bin", dir + L"addy_stat.bin");
    if (!engine._mappedUse.HasRanker()) return 2;
    std::ifstream in(argv[2], std::ios::binary);
    std::ofstream out(argv[3], std::ios::binary);
    if (!in || !out) return 3;
    std::vector<DictionaryEngine::RankProbe> choices;
    engine.rankProbe = &choices;
    std::string line;
    out << std::fixed << std::setprecision(2);
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t i = line.find('\t'), j = line.find('\t', i + 1);
        if (j == std::string::npos) return 4;
        const std::string kana = line.substr(i + 1, j - i - 1);
        StatLattice lattice;
        StatResult best;
        choices.clear();
        engine.ClearLeft();
        engine.StatDecode(decode(kana), best, lattice, false, true);
        std::stable_sort(choices.begin(), choices.end(), [](const auto& x, const auto& y){ return x.total < y.total; });
        out << kana << '\t' << line.substr(j + 1, line.find('\t', j + 1) - j - 1) << '\t'
            << (choices.empty() ? -1 : choices.front().solo ? 1 : engine._rankOpen ? 2 : 0);
        std::set<std::wstring> seen;
        for (const auto& x : choices) {
            if (x.total - choices.front().total > 18000 || seen.size() >= 20) break;
            if (seen.insert(x.text).second)
                out << '\t' << encode(x.text) << '\t' << x.total - choices.front().total
                    << '\t' << x.chars - choices.front().chars << '\t' << x.cost - choices.front().cost
                    << '\t' << x.pairs - choices.front().pairs;
        }
        out << '\n';
    }
    return out ? 0 : 5;
}
