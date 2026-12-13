// Addy IME v1.2.3: for every sentence of a corpus, ask the statistical model how far the expected text is from
// its own best path. Used (a) to find reading / expected typos in a hand-written corpus (expected unreachable)
// and (b) to sort failures into "the model already prefers the expected text" / "close" / "far" / "unreachable".
//   oracle <dictDir> <in.tsv romaji\treading\texpected[\tcat]> <out.tsv>
// out: reading \t best-alternative \t margin (-1 = unreachable) \t model's best text \t model's best cost
#define private public
#include "Dictionary.h"
#undef private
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
static std::vector<std::wstring> Split(const std::wstring& s, const std::wstring& sep) {
    std::vector<std::wstring> v; size_t p = 0;
    while (true) { size_t q = s.find(sep, p); v.push_back(s.substr(p, q == std::wstring::npos ? q : q - p)); if (q == std::wstring::npos) break; p = q + sep.size(); }
    return v;
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 4) { fwprintf(stderr, L"usage: oracle <dictDir> <in.tsv> <out.tsv>\n"); return 2; }
    std::wstring dir = argv[1]; if (dir.back() != L'\\') dir += L'\\';
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    DictionaryEngine eng;
    eng.OpenMappedDictsFromPaths(dir + L"addy_dict.bin", dir + L"addy_en.bin", dir + L"addy_net.bin",
                                 dir + L"addy_extra.bin", dir + L"addy_lm.bin", dir + L"addy_stat.bin");
    if (!eng.HasStatModel()) { fwprintf(stderr, L"addy_stat.bin not loaded\n"); return 2; }
    std::ifstream in(argv[2], std::ios::binary);
    std::ofstream out(argv[3], std::ios::binary);
    std::string ln;
    while (std::getline(in, ln)) {
        if (!ln.empty() && ln.back() == '\r') ln.pop_back();
        if (ln.empty()) continue;
        auto cols = Split(U2W(ln), L"\t");
        if (cols.size() < 3) continue;
        const std::wstring& kana = cols[1];
        StatResult sr; StatLattice lat;
        std::wstring bestAlt; int bestMargin = -1; std::wstring sText; int sCost = 0;
        std::wstring sDetail, eDetail;
        auto detail = [&](const StatResult& r) {
            std::wstring d; uint16_t prevRid = 0;
            for (size_t i = 0; i < r.words.size(); ++i) {
                const auto& w = r.words[i];
                if (i) d += L" ";
                d += w.surface + L"{" + std::to_wstring(w.lid) + L"/" + std::to_wstring(w.rid) + L" w" + std::to_wstring(w.wcost) +
                     L" c" + std::to_wstring(eng._mappedStat.Conn(prevRid, w.lid)) + L"}";
                prevRid = w.rid;
            }
            if (!r.words.empty()) d += L" eos" + std::to_wstring(eng._mappedStat.Conn(prevRid, 0));
            return d;
        };
        if (eng.StatDecode(kana, sr, lat, false)) {
            sText = sr.Text(); sCost = sr.cost;
            if (argc >= 5) sDetail = detail(sr);
            for (const auto& alt : Split(cols[2], L" || ")) {
                StatResult ep;
                int cc = lat.ConstrainedCost(0, kana.size(), alt, argc >= 5 ? &ep : nullptr);
                if (cc >= StatLattice::kInf) { if (bestAlt.empty()) bestAlt = alt; continue; }
                int m = cc - lat.BestCost();
                if (bestMargin < 0 || m < bestMargin) { bestMargin = m; bestAlt = alt; if (argc >= 5) eDetail = detail(ep); }
            }
        } else bestAlt = cols[2];
        out << W2U(kana) << "\t" << W2U(bestAlt) << "\t" << bestMargin << "\t" << W2U(sText) << "\t" << sCost;
        if (argc >= 5) out << "\t" << W2U(sDetail) << "\t" << W2U(eDetail);
        out << "\n";
    }
    return 0;
}
