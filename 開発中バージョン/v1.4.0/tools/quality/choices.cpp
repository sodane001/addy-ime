// Development only. Export evidence for alternatives after clause conversion.
// choices.exe dict in.tsv out.tsv  (input format as in sim.cpp)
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
    std::string line;
    out << std::fixed << std::setprecision(3);
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t i = line.find('\t'), j = line.find('\t', i + 1);
        if (j == std::string::npos) return 4;
        const auto kana = decode(line.substr(i+1, j-i-1));
        const auto clauses = engine.SegmentIntoClauses(kana, false, false);
        std::wstring whole, prev;
        struct Trial {
            size_t offset, rank, part;
            std::wstring a, b, reading;
            float margin;
            bool kanji;
            double sentence, prior, relative;
            bool hint, altHint;
            int neighbours;
        };
        std::vector<Trial> list;
        for (size_t k = 0; k < clauses.size(); ++k) {
            const auto& r = clauses[k];
            const auto choices = engine.Convert(r, r, false, false, 9, true, false, true, true, prev, k);
            if (!choices.empty() && engine._shortText135.empty()) {
                engine._clausePos134 = k;
                std::wstring l, h;
                engine.Around1210(r, prev, l, h);
                const auto* hint = engine.HintAt134(k);
                const auto& a = choices[0].text;
                const auto text = l + a + h;
                AddyContextModel::Sentence state(engine._context134, text, engine._contextWork134);
                for (size_t p = 1; p < choices.size() && (!l.empty() || !h.empty()); ++p) {
                    auto& b = choices[p].text;
                    bool kanji = false;
                    float evidence = state.Difference(l+b+h, 1, &kanji, 0.14f, 3);
                    if (evidence < 0.25f) continue;
                    const auto cost = [&](const std::wstring& s) { return engine._mappedUse.Cost(s, false, false); };
                    double prior = cost(a) - cost(b);
                    double sentence = cost(text) - cost(l+b+h);
                    double rel = engine.ContextFor1210(l, b, a, h);
                    list.push_back({whole.size(),p+1,k,a,b,r,evidence,kanji,sentence,prior,rel,
                                    hint && *hint==a,hint && *hint==b,int(l.size()+h.size())});
                }
                engine._clausePos134 = std::wstring::npos;
            }
            prev = choices.empty() ? r : choices.front().text;
            whole += prev;
        }
        for (const auto& t : list) {
            out << encode(kana) << '\t' << line.substr(j+1, line.find('\t', j+1)-j-1) << '\t'
                << encode(whole) << '\t' << encode(whole.substr(0,t.offset)+t.b+whole.substr(t.offset+t.a.size())) << '\t'
                << encode(t.a) << '\t' << encode(t.b) << '\t' << encode(t.reading) << '\t'
                << t.rank << '\t' << t.margin << '\t' << t.kanji << '\t' << t.sentence << '\t' << t.prior << '\t'
                << t.relative << '\t' << t.hint << '\t' << t.altHint << '\t' << t.neighbours << '\n';
        }
    }
    CoUninitialize();
    return 0;
}
