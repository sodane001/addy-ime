// Every rendering the ranker chooses from, with the parts of its score and its features (RankModel.h): material for ranktrain.exe.
//   nbest12 <dictDir> <input.tsv: category, reading, expected || ...> <out>     -> <out>.tsv (S reading, expected, text now ; P text) and <out>.bin
//   .bin, per sentence: uint16 renderings, then for each: 6 floats (cost, characters, rare, own, pairs, words), uint16 n, n * uint64 (features that not all renderings share)
#define private public
#include "Dictionary.h"
#undef private
#include <fstream>
#include <map>
static std::wstring U2W(const std::string& s) { if (s.empty()) return L""; int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0); std::wstring w(n, L'\0'); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n); return w; }
static std::string U(const std::wstring& w) { if (w.empty()) return ""; int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr); std::string s(n, '\0'); WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr); return s; }
int wmain(int argc, wchar_t** argv) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); std::wstring dir = argv[1]; dir += L"\\"; DictionaryEngine e;
    e.OpenMappedDictsFromPaths(dir + L"addy_dict.bin", dir + L"addy_en.bin", dir + L"addy_net.bin", dir + L"addy_extra.bin", dir + L"addy_lm.bin", dir + L"addy_stat.bin");
    if (!e._mappedUse.HasWords()) { printf("no version 6 table\n"); return 1; }
    if (const char* b = getenv("CLASSBITS")) if (e._mappedUse._k.classSlots) e._mappedUse._k.classBits = (uint32_t)atoi(b);
    if (const wchar_t* tune = _wgetenv(L"NBTUNE")) { std::wstring s(tune); for (size_t p = 0; p < s.size();) { size_t q = s.find(L';', p); if (q == std::wstring::npos) q = s.size(); const std::wstring kv = s.substr(p, q - p); p = q + 1; const size_t eq = kv.find(L'='); if (eq != std::wstring::npos && !e.SetTuneByName(kv.substr(0, eq), _wtoi(kv.c_str() + eq + 1))) printf("unknown key\n"); } }
    std::ifstream in(argv[2], std::ios::binary); const std::wstring base = argv[3]; std::ofstream out((base + L".tsv").c_str(), std::ios::binary), bin((base + L".bin").c_str(), std::ios::binary); std::string ln; size_t n = 0, none = 0;
    std::vector<DictionaryEngine::RankProbe> v; e.rankProbe = &v;
    while (std::getline(in, ln)) {
        if (!ln.empty() && ln.back() == '\r') ln.pop_back(); std::vector<std::string> c; size_t p = 0; while (true) { size_t q = ln.find('\t', p); c.push_back(ln.substr(p, q == std::string::npos ? q : q - p)); if (q == std::string::npos) break; p = q + 1; }
        if (c.size() < 3 || c[1].empty()) continue; ++n; v.clear(); StatResult s; StatLattice lat; if (c.size() >= 6) e.SetLeft(U2W(c[4]), U2W(c[5])); else e.ClearLeft(); const bool ok = e.StatDecode(U2W(c[1]), s, lat, false, true);
        out << "S\t" << c[1] << "\t" << c[2] << "\t" << U(ok ? s.Text() : L"") << "\n"; none += v.empty();
        std::map<uint64_t, int> count; for (auto& x : v) { std::sort(x.features.begin(), x.features.end()); uint64_t last = 0; for (uint64_t f : x.features) { if (f != last) ++count[f]; last = f; } }
        const uint16_t k = (uint16_t)v.size(); bin.write((const char*)&k, 2);
        for (auto& x : v) {
            out << "P\t" << U(x.text) << "\n"; float d[12] = {}; { float* q = d + (x.solo ? 6 : 0); q[0] = (float)x.cost; q[1] = (float)x.chars; q[2] = (float)x.rare; q[3] = (float)x.own; q[4] = (float)x.pairs; q[5] = (float)x.words; } bin.write((const char*)d, sizeof d);
            // (a feature every rendering has, but not equally often, stays)
            std::vector<uint64_t> f; for (uint64_t h : x.features) { bool same = count[h] == (int)v.size(); if (same) { const auto times = [&](const DictionaryEngine::RankProbe& y) { auto r = std::equal_range(y.features.begin(), y.features.end(), h); return r.second - r.first; }; const auto t0 = times(v[0]); for (auto& y : v) if (times(y) != t0) { same = false; break; } } if (!same) f.push_back(h); }
            const uint16_t m = (uint16_t)f.size(); bin.write((const char*)&m, 2); bin.write((const char*)f.data(), (std::streamsize)(8 * f.size()));
        }
    }
    printf("%zu sentences, %zu without renderings\n", n, none);
}
