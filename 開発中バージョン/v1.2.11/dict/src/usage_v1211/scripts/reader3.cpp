// Cuts sentences into words (the word model run backwards, spelling -> reading; rare readings pay as in the engine) and writes their units (RankModel.h).
//   reader <dictDir> <sentences.txt> <out.tsv>      out: sentence \t reading \t units
#define private public
#include "Dictionary.h"
#undef private
#include <fstream>
#include <map>
static std::wstring U2W(const std::string& s) { if (s.empty()) return L""; int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0); std::wstring w(n, L'\0'); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n); return w; }
static std::string U(const std::wstring& w) { if (w.empty()) return ""; int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr); std::string s(n, '\0'); WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr); return s; }
struct Tok { std::wstring r; uint16_t lid, rid; int cost; };
struct Node { int cost; int prev; uint16_t rid; size_t start; const std::wstring* r; std::wstring own; uint16_t lid; };
int wmain(int argc, wchar_t** argv) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); std::wstring dir = argv[1]; dir += L"\\"; DictionaryEngine e;
    e.OpenMappedDictsFromPaths(dir + L"addy_dict.bin", dir + L"addy_en.bin", dir + L"addy_net.bin", dir + L"addy_extra.bin", dir + L"addy_lm.bin", dir + L"addy_stat.bin");
    const MappedStatDict& d = e._mappedStat;
    std::unordered_map<std::wstring, std::vector<Tok>> by; size_t longest = 1;
    for (uint32_t k = 0; k < d._keyCount; ++k) {
        const auto& ix = d._index[k]; const std::wstring r(d._keyPool + ix.keyOff, ix.keyLen); uint32_t cnt = 0; const AddyStatToken* t = d.Lookup(r, cnt);
        for (uint32_t i = 0; t && i < cnt; ++i) { std::wstring s(d.Surface(t[i])); if (s.size() > 16) continue; longest = std::max(longest, s.size()); by[s].push_back({ r, t[i].lid, t[i].rid, t[i].cost + e.RareWord(t[i].lid, r, s) }); }
    }
    std::ifstream in(argv[2], std::ios::binary); std::ofstream out(argv[3], std::ios::binary); std::string ln; size_t n = 0, bad = 0;
    const std::wstring marks = L"、。「」『』（）()！？!?・…ー〜～,. 　";
    while (std::getline(in, ln)) {
        if (!ln.empty() && ln.back() == '\r') ln.pop_back(); const std::wstring s = U2W(ln); if (s.empty()) continue; ++n;
        std::vector<Node> v; std::vector<std::vector<int>> at(s.size() + 1); v.push_back({ 0, -1, 0, 0, nullptr, L"", 0 }); at[0].push_back(0);
        for (size_t i = 0; i < s.size(); ++i) {
            if (at[i].empty()) continue;
            const auto add = [&](size_t len, const std::wstring* r, const std::wstring& own, uint16_t lid, uint16_t rid, int cost) {
                int best = INT_MAX, from = -1;
                for (int p : at[i]) { const int c = v[p].cost + d.Conn(v[p].rid, lid) + cost; if (c < best) { best = c; from = p; } }
                if (from < 0) return; Node x{ best, from, rid, i, r, own, lid }; v.push_back(x); at[i + len].push_back((int)v.size() - 1);
            };
            bool any = false;
            for (size_t len = 1; len <= longest && i + len <= s.size(); ++len) {
                const auto it = by.find(s.substr(i, len)); if (it == by.end()) continue; any = true;
                for (const auto& t : it->second) add(len, &t.r, L"", t.lid, t.rid, t.cost);
            }
            const wchar_t c = s[i];
            if (marks.find(c) != std::wstring::npos) { add(1, nullptr, std::wstring(1, c), MappedStatDict::kIdSymbol, MappedStatDict::kIdSymbol, 1000); any = true; }
            if (c >= 0x30A1 && c <= 0x30F6) { // an unknown Katakana word
                size_t l = 1; while (i + l < s.size() && ((s[i + l] >= 0x30A1 && s[i + l] <= 0x30F6) || s[i + l] == L'ー')) ++l;
                std::wstring r; for (size_t j = 0; j < l; ++j) r += s[i + j] == L'ー' ? L'ー' : (wchar_t)(s[i + j] - 0x60);
                if (i == 0 || !((s[i - 1] >= 0x30A1 && s[i - 1] <= 0x30F6) || s[i - 1] == L'ー')) { add(l, nullptr, r, MappedStatDict::kIdNoun, MappedStatDict::kIdNoun, 9000 + 300 * (int)l); any = true; }
            }
            if (!any && c >= 0x3041 && c <= 0x3096) add(1, nullptr, std::wstring(1, c), MappedStatDict::kIdNoun, MappedStatDict::kIdNoun, 9000);
        }
        int best = INT_MAX, end = -1; for (int p : at[s.size()]) { const int c = v[p].cost + d.Conn(v[p].rid, 0); if (c < best) { best = c; end = p; } }
        if (end < 0) { ++bad; out << U(s) << "\t\t\n"; continue; }
        std::vector<int> path; for (int p = end; p > 0; p = v[p].prev) path.push_back(p); std::reverse(path.begin(), path.end());
        std::wstring r; std::vector<AddyRank::Word> words; for (size_t k = 0; k < path.size(); ++k) { const Node& x = v[path[k]]; const std::wstring& y = x.r ? *x.r : x.own; const size_t to = k + 1 < path.size() ? v[path[k + 1]].start : s.size(); r += y; words.push_back({ y, std::wstring_view(s).substr(x.start, to - x.start), x.lid }); }
        std::vector<AddyRank::Unit> units; std::vector<std::wstring> names; AddyRank::Units(words, units, &names); std::string u; for (const auto& n1 : names) u += (u.empty() ? "" : " ") + U(n1);
        out << U(s) << "\t" << U(r) << "\t" << u << "\n";
    }
    printf("%zu sentences, %zu without a reading\n", n, bad);
}
