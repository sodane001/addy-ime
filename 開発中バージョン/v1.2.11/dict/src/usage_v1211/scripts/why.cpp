#define private public
#include "Dictionary.h"
#undef private
#include <fstream>
#include <map>
static std::wstring U2W(const std::string& s) { if (s.empty()) return L""; int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0); std::wstring w(n, L'\0'); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n); return w; }
static std::string U(const std::wstring& w) { if (w.empty()) return ""; int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr); std::string s(n, '\0'); WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr); return s; }
namespace AddyRank {
inline std::vector<Word>* W0; inline std::wstring nm(const Unit& u) { return std::wstring((*W0)[(size_t)u.word].surface); }
    template <class F> void Named(const std::vector<Word>& w, const std::vector<Unit>& u, bool begins, bool ends, uint32_t classBits, F&& add) {
        static const uint64_t kBegin = Hash(L"^"), kEnd = Hash(L"$");
        uint64_t before = kBegin;
        int kindBefore = 31;
        std::vector<uint64_t> spelled(w.size());
        for (size_t i = 0; i < w.size(); ++i) {
            const uint64_t s = spelled[i] = Hash(w[i].surface);
            const int k = KindOf(w[i].lid);
            add(L"word " + std::wstring(w[i].surface) + L":" + kKinds[k], Mix(s * 3 + (uint64_t)k * 0x9E3779B97F4A7C15ull + 1));                                      // the word as this part of speech
            add(L"read " + std::wstring(w[i].surface) + L"/" + std::wstring(w[i].reading), Mix(s * 5 + Hash(w[i].reading) + 6));                                                       // ... read like this
            add(L"pos " + std::to_wstring(w[i].lid), Mix(7ull << 56 | w[i].lid));                                                                // the exact part of speech
            add(L"len", Mix(11ull << 56 | (uint64_t)k << 32 | (w[i].reading.size() & 255) << 8 | (w[i].surface.size() & 255))); // how long, how short in writing
            for (const wchar_t c : w[i].surface) if (IsKanji(c)) add(std::wstring(L"kanji ") + c, Mix(12ull << 56 | (uint16_t)c));       // its Kanji
        }
        for (size_t i = 0; i <= w.size(); ++i) {
            const uint64_t s = i < w.size() ? spelled[i] : kEnd;
            const int k = i < w.size() ? KindOf(w[i].lid) : 30;
            if ((i || begins) && (i < w.size() || ends)) {
                add(L"next " + std::wstring(i ? w[i-1].surface : L"^") + L"|" + std::wstring(i < w.size() ? w[i].surface : L"$"), Mix(before * 7 + s * 11 + 2));                                                          // two neighbours
                add(std::wstring(L"kinds ") + (i ? kKinds[kindBefore] : L'^') + (i < w.size() ? kKinds[k] : L'$'), Mix(8ull << 56 | (uint64_t)kindBefore << 8 | (uint64_t)k));                             // their parts of speech
                const bool fa = i && Function(kindBefore), fb = i < w.size() && Function(k);
                if (fa != fb) add(L"half " + (fa ? std::wstring(w[i-1].surface) : std::wstring(1, i ? kKinds[kindBefore] : L'^')) + L"|" + (fb ? std::wstring(w[i].surface) : std::wstring(1, i < w.size() ? kKinds[k] : L'$')), Mix((fa ? before : (uint64_t)(kindBefore + 1) << 40) * 13 + (fb ? s : (uint64_t)(k + 1) << 40) * 17 + 9)); // を before a verb, まで after a time ...
            }
            before = s;
            kindBefore = k;
        }
        std::wstring between;
        for (size_t i = 0; i < u.size(); ++i) {
            if (i + 1 < u.size()) {
                between.clear();
                for (int q = u[i].word + 1; q < u[i + 1].word; ++q) between += w[(size_t)q].surface;
                if (between.size() <= 6) add(L"frame " + nm(u[i]) + L"|" + between + L"|" + nm(u[i+1]), Mix(u[i].key * 19 + u[i + 1].key * 23 + Hash(between) * 29 + 3)); // 席|を|取
            }
            for (size_t j = i + 1; j < u.size(); ++j) add(L"pair " + nm(u[i]) + L" " + nm(u[j]), Mix((u[i].key + u[j].key) * 31 + 4));              // two content words anywhere
        }
        if (!classBits) return;
        for (size_t i = 0; i < u.size(); ++i) for (size_t j = i + 1; j < u.size(); ++j) {
            const Unit &a = u[i], &b = u[j];
            for (int q = 0; q < b.classes; ++q) if (classBits & (Topic(b.cls[q]) ? 1 : 16)) add(L"class " + nm(a) + L" ~" + std::to_wstring(b.cls[q]) + L"(" + nm(b) + L")", Mix(a.key * 103 + b.cls[q] * 0x9E3779B97F4A7C15ull + 14)); // 洗剤 ... something about cleaning
            for (int q = 0; q < a.classes; ++q) if (classBits & (Topic(a.cls[q]) ? 1 : 16)) add(L"class " + nm(b) + L" ~" + std::to_wstring(a.cls[q]) + L"(" + nm(a) + L")", Mix(b.key * 103 + a.cls[q] * 0x9E3779B97F4A7C15ull + 14));
            if ((classBits & 2) && a.classes && b.classes) {
                uint64_t same = 0;
                for (int q = 0; q < a.classes; ++q) if (Topic(a.cls[q])) for (int r = 0; r < b.classes; ++r) if (a.cls[q] == b.cls[r]) { ++same; add(L"same class " + std::to_wstring(a.cls[q]), Mix(16ull << 56 | a.cls[q])); }
                if (same) add(L"pos " + std::to_wstring(w[i].lid), Mix(17ull << 56 | same));                                                     // both about the same thing
                else if (Topic(a.cls[0]) && Topic(b.cls[0])) {
                    const uint64_t x = a.cls[0] < b.cls[0] ? a.cls[0] : b.cls[0], y = a.cls[0] < b.cls[0] ? b.cls[0] : a.cls[0];
                    add(L"other classes", Mix(18ull << 56 | x << 8 | y));
                    add(L"other", Mix(19ull << 56));
                }
            }
        }
    }
}

// why <tables> <in.tsv: reading TAB text A TAB text B> <out.txt>
int wmain(int argc, wchar_t** argv) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); std::wstring dir = argv[1]; dir += L"\\"; DictionaryEngine e;
    e.OpenMappedDictsFromPaths(dir + L"addy_dict.bin", dir + L"addy_en.bin", dir + L"addy_net.bin", dir + L"addy_extra.bin", dir + L"addy_lm.bin", dir + L"addy_stat.bin");
    std::ifstream in(argv[2], std::ios::binary); std::ofstream out(argv[3], std::ios::binary); std::string ln;
    while (std::getline(in, ln)) {
        std::vector<std::wstring> c; { std::wstring l = U2W(ln); size_t p = 0; while (true) { size_t q = l.find(L'\t', p); c.push_back(l.substr(p, q == std::wstring::npos ? q : q - p)); if (q == std::wstring::npos) break; p = q + 1; } }
        StatLattice lat; StatResult best; if (c.size() < 3 || !e.BuildStat(c[0], lat, false) || !lat.Best(best)) continue;
        std::vector<StatLattice::RankedPath> P; lat.Ranked(40, 4000, P); std::map<std::wstring, double> F[2]; bool have[2] = {}; double dense[2][5] = {}; const auto& r = e._mappedUse.Rank();
        for (int x = 0; x < 2; ++x) for (auto& p : P) if (p.text == c[1 + x]) {
            have[x] = true; std::vector<AddyRank::Word> w; std::vector<AddyRank::Unit> u; DictionaryEngine::UseText use; lat.EachWord(p, [&](int, std::wstring_view rd, std::wstring_view s, uint16_t lid, uint16_t) { w.push_back({ rd, s, lid }); use.Add(s, false, lid, rd); });
            AddyRank::Units(w, u); e._mappedUse.Classes(u); AddyRank::W0 = &w; AddyRank::Named(w, u, true, true, e._mappedUse._k.classBits, [&](const std::wstring& n, uint64_t h) { const uint32_t v = AddyUsageTable::Value(e._mappedUse._w, e._mappedUse._k.weightSlots, h); F[x][n] += v ? ((int)v - 128) * (double)e._mappedUse._k.weightUnit : 0.0; });
            dense[x][0] = -p.cost / r.theta; dense[x][1] = -e._mappedUse.Cost(use.text, true, true, 10.0, 5.0, use.inner) * 200.0 * r.capped / r.theta; dense[x][2] = e.UseTogether(use) * r.pairs / r.theta; dense[x][3] = -r.word * (double)w.size() / r.theta;
            int rare = 0; lat.EachWord(p, [&](int, std::wstring_view rd, std::wstring_view s, uint16_t lid, uint16_t) { rare += e.RareWord(lid, rd, s); }); dense[x][4] = -rare * 0.2 * r.rare / r.theta; break;
        }
        char b[300]; out << U(c[1]) << " | " << U(c[2]) << (have[0] && have[1] ? "" : "  (not in the list)") << "\n"; if (!have[0] || !have[1]) continue;
        double sum = 0; for (auto& f : F[1]) F[0][f.first]; std::vector<std::pair<double, std::wstring>> D; for (auto& f : F[0]) { const double d = f.second - (F[1].count(f.first) ? F[1][f.first] : 0.0); if (d) D.push_back({ d, f.first }); sum += d; }
        sprintf(b, "  A - B in nats: cost %.2f characters %.2f pairs %.2f words %.2f rare %.2f weights %.2f = %.2f\n", dense[0][0] - dense[1][0], dense[0][1] - dense[1][1], dense[0][2] - dense[1][2], dense[0][3] - dense[1][3], dense[0][4] - dense[1][4], sum, sum + dense[0][0] - dense[1][0] + dense[0][1] - dense[1][1] + dense[0][2] - dense[1][2] + dense[0][3] - dense[1][3] + dense[0][4] - dense[1][4]); out << b;
        std::sort(D.begin(), D.end(), [](auto& x, auto& y) { return std::abs(x.first) > std::abs(y.first); }); out << "  "; for (size_t i = 0; i < D.size() && i < 22; ++i) { sprintf(b, " %+.2f ", D[i].first); out << b << U(D[i].second) << ";"; } out << "\n";
    }
}
