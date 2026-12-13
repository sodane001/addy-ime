// Addy IME v1.2.1: fold Addy's curated knowledge (addy_lm.bin unigrams + the FrequentTop table) into the
// statistical model as compound tokens, and probe single readings.
//
//   lm_fold fold  <dictDir> <report.tsv>
//       For every curated (reading r -> surface s) decode r alone with addy_stat.bin and write one row:
//         kind \t source \t r \t s \t statBest \t delta \t cost \t lid \t rid \t lmBias \t lmPos \t nBest \t nTarget
//              [\t nTargetSegments \t target path]      (fold rows only)
//       kind = agree   the model already converts r to s
//              fold    the lattice can spell s; `cost`/`lid`/`rid` describe a compound token (r, s) whose isolated
//                      path cost equals the model's best path for r (margin 0). delta = ConstrainedCost - BestCost.
//              unreach the lattice cannot spell s at all (cost/lid/rid empty)
//       tools/sim/lm_fold_filter.py turns this report into dict/src/stat_fold_v121.tsv (filters + margin).
//
//   lm_fold probe <dictDir> <readings.txt> <out.txt>
//       readings.txt: one "reading[\ttarget surface]" per line (UTF-8). Prints segmentation, words (lid, cost),
//       the path cost and, when a target is given, its constrained cost and path.
//
// Build:  x86_64-w64-mingw32-g++ -std=c++17 -O2 -DUNICODE -D_UNICODE -municode -static -I <src\ime_core>
//             lm_fold.cpp -o lm_fold.exe -lole32 -loleaut32 -luuid -luser32 -ladvapi32 -lshell32
#define private public
#include "Dictionary.h"
#undef private
#include <fstream>
#include <map>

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

static std::wstring DescribePath(const StatResult& r) {
    std::wstring o;
    for (size_t si = 0; si < r.segments.size(); ++si) {
        if (si) o += L" | ";
        for (size_t wi = 0; wi < r.segments[si].wordCount; ++wi) {
            const auto& w = r.words[r.segments[si].firstWord + wi];
            if (wi) o += L"+";
            o += w.surface + L"{" + std::to_wstring(w.lid) + (w.lid != w.rid ? L">" + std::to_wstring(w.rid) : L"") +
                 L"," + std::to_wstring(w.wcost) + L"}";
        }
    }
    return o;
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 4) { fwprintf(stderr, L"usage: lm_fold fold <dictDir> <report.tsv> | lm_fold probe <dictDir> <readings.txt> <out.txt>\n"); return 2; }
    std::wstring mode = argv[1];
    std::wstring dir = argv[2]; if (dir.back() != L'\\') dir += L'\\';
    MappedStatDict stat;
    if (!stat.Open(dir + L"addy_stat.bin")) { fwprintf(stderr, L"cannot open addy_stat.bin\n"); return 2; }
    const std::vector<StatExtraWord> noExtras;

    if (mode == L"probe") {
        if (argc < 5) return 2;
        std::ifstream in(argv[3], std::ios::binary);
        std::ofstream out(argv[4], std::ios::binary);
        std::string ln;
        while (std::getline(in, ln)) {
            if (!ln.empty() && ln.back() == '\r') ln.pop_back();
            if (ln.empty() || ln[0] == '#') continue;
            std::wstring w = U2W(ln), target;
            size_t tab = w.find(L'\t');
            if (tab != std::wstring::npos) { target = w.substr(tab + 1); w.erase(tab); }
            StatLattice lat; StatResult best;
            if (!lat.Build(stat, w, noExtras) || !lat.Best(best)) { out << W2U(w) << "\tFAILED\n"; continue; }
            out << W2U(w) << "\t" << W2U(best.Text()) << "\tcost=" << best.cost << "\t" << W2U(DescribePath(best)) << "\n";
            if (!target.empty()) {
                StatResult tp;
                int c = lat.ConstrainedCost(0, w.size(), target, &tp);
                if (c >= StatLattice::kInf) out << "    target " << W2U(target) << "\tUNREACHABLE\n";
                else out << "    target " << W2U(target) << "\tcost=" << c << " (+" << (c - best.cost) << ")\t" << W2U(DescribePath(tp)) << "\n";
            }
        }
        return 0;
    }

    if (mode != L"fold") return 2;
    MappedLmDict lm;
    if (!lm.Open(dir + L"addy_lm.bin")) { fwprintf(stderr, L"cannot open addy_lm.bin\n"); return 2; }

    struct Item { std::wstring r, s; int bias = 0, pos = 0; const char* src = "lm"; };
    std::vector<Item> items;
    for (uint32_t i = 0; i < lm._uniCount; ++i) {
        const auto& rec = lm._uniIndex[i];
        if (rec.keyOffset + (size_t)rec.keyLen * 2 > lm._dataSize || rec.surfOffset + (size_t)rec.surfLen * 2 > lm._dataSize) continue;
        Item it;
        it.r.assign(reinterpret_cast<const wchar_t*>(lm._data + rec.keyOffset), rec.keyLen);
        it.s.assign(reinterpret_cast<const wchar_t*>(lm._data + rec.surfOffset), rec.surfLen);
        it.bias = rec.costBias; it.pos = rec.posClass;
        items.push_back(std::move(it));
    }
    size_t lmCount = items.size();
    {
        std::map<std::wstring, std::wstring> sorted(DictionaryEngine::FrequentTopTable().begin(), DictionaryEngine::FrequentTopTable().end());
        for (const auto& kv : sorted) { Item it; it.r = kv.first; it.s = kv.second; it.src = "freq"; items.push_back(std::move(it)); }
    }

    std::ofstream out(argv[3], std::ios::binary);
    size_t agree = 0, fold = 0, unreach = 0, skipped = 0;
    for (const auto& it : items) {
        if (it.r.empty() || it.s.empty() || it.r.size() > StatLattice::kMaxWordLen) { ++skipped; continue; }
        StatLattice lat; StatResult best;
        if (!lat.Build(stat, it.r, noExtras) || !lat.Best(best)) { ++skipped; continue; }
        std::wstring bestText = best.Text();
        std::string head = std::string(it.src) + "\t" + W2U(it.r) + "\t" + W2U(it.s) + "\t" + W2U(bestText);
        std::string tail = std::to_string(it.bias) + "\t" + std::to_string(it.pos) + "\t" + std::to_string(best.words.size());
        if (bestText == it.s) {
            ++agree;
            out << "agree\t" << head << "\t0\t\t\t\t" << tail << "\t" << best.words.size() << "\n";
            continue;
        }
        StatResult tp;
        int c = lat.ConstrainedCost(0, it.r.size(), it.s, &tp);
        if (c >= StatLattice::kInf || tp.words.empty()) {
            ++unreach;
            out << "unreach\t" << head << "\t\t\t\t\t" << tail << "\t0\n";
            continue;
        }
        ++fold;
        uint16_t lid = tp.words.front().lid, rid = tp.words.back().rid;
        // isolated path of a single token = Conn(BOS,lid) + cost + edge penalties + Conn(rid,EOS)
        int cost = best.cost - stat.Conn(0, lid) - stat.Conn(rid, 0) - stat.PrefixPenalty(lid) - stat.SuffixPenalty(rid);
        out << "fold\t" << head << "\t" << (c - best.cost) << "\t" << cost << "\t" << lid << "\t" << rid << "\t" << tail
            << "\t" << tp.words.size() << "\t" << tp.segments.size() << "\t" << W2U(DescribePath(tp)) << "\n";
    }
    printf("lm unigrams=%zu freqTop=%zu agree=%zu fold=%zu unreachable=%zu skipped=%zu\n",
           lmCount, items.size() - lmCount, agree, fold, unreach, skipped);
    return 0;
}
