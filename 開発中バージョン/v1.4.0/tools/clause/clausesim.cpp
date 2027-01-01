// Clause-by-clause typing: every clause is converted on its own, after the clause before it was committed (correctly).
// clausesim <dict folder> <in.tsv: reading \t expected \t clause before \t text before> <out.tsv> [ms 0|1] [cut]
// cut: the clause was cut anew with Shift + arrow keys (OP_CONVERT: ConvertClause since v1.2.10, Convert before)
#include "../IsolatedTest.h"
#define private public
#include "Dictionary.h"
#undef private
#undef SHGetFolderPathW
#include "../ConvertPart.h"
#include <fstream>
#include <chrono>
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
    const bool ms = argc > 4 && argv[4][0] == L'1', cut = argc > 5 && std::wstring(argv[5]) == L"cut";
    std::wstring dir = argv[1]; if (dir.back() != L'\\') dir += L'\\';
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    DictionaryEngine eng;
    eng.OpenMappedDictsFromPaths(dir + L"addy_dict.bin", dir + L"addy_en.bin", dir + L"addy_net.bin", dir + L"addy_extra.bin", dir + L"addy_lm.bin", dir + L"addy_stat.bin");
#ifdef HAS_LEFT
    if (const wchar_t* tune = _wgetenv(L"ADDY_TUNE")) {
        std::wstring t(tune); size_t p = 0;
        while (p < t.size()) {
            size_t q = t.find(L';', p); if (q == std::wstring::npos) q = t.size();
            const std::wstring kv = t.substr(p, q - p); p = q + 1;
            const size_t eq = kv.find(L'='); if (eq != std::wstring::npos) eng.SetTuneByName(kv.substr(0, eq), _wtoi(kv.c_str() + eq + 1));
        }
    }
#endif
    std::ifstream in(argv[2], std::ios::binary);
    std::ofstream out(argv[3], std::ios::binary);
    std::string ln; double total = 0; size_t n = 0;
    while (std::getline(in, ln)) {
        if (!ln.empty() && ln.back() == '\r') ln.pop_back();
        const std::wstring w = U2W(ln);
        const size_t a = w.find(L'\t'), b = a == std::wstring::npos ? a : w.find(L'\t', a + 1);
        if (b == std::wstring::npos) { out << "\n"; continue; }
        const size_t c4 = w.find(L'\t', b + 1), c5 = c4 == std::wstring::npos ? c4 : w.find(L'\t', c4 + 1);
        const std::wstring reading = w.substr(0, a), left = w.substr(b + 1, c4 == std::wstring::npos ? c4 : c4 - b - 1);
        const std::wstring full = c4 == std::wstring::npos ? left : w.substr(c4 + 1, c5 == std::wstring::npos ? c5 : c5 - c4 - 1), fullR = c5 == std::wstring::npos ? L"" : w.substr(c5 + 1);
        const auto t0 = std::chrono::high_resolution_clock::now();
#ifdef HAS_LEFT
#ifdef HAS_PIECES // v1.2.11: the whole sentence so far with its reading, clause by clause as it was committed
        static const bool kLast = _wgetenv(L"CTX_LAST") != nullptr;
        if (kLast || fullR.empty()) eng.SetLeft(left, L""); else eng.SetLeft(full, fullR);
#else
        std::wstring plain; for (const wchar_t c : full) if (c != L'\x1F') plain += c;
        static const bool kFull = _wgetenv(L"CTX_FULL") != nullptr; eng.leftText = kFull ? plain : left;
#endif
#endif
        const std::vector<std::wstring> segs = cut ? std::vector<std::wstring>{ reading } : eng.SegmentIntoClauses(reading, ms);
#ifdef HAS_LEFT
#ifdef HAS_PIECES
        if (cut) eng.ClearLeft();
#else
        if (cut) eng.leftText.clear();
#endif
#endif
        std::wstring T, L, ctx = left;
        for (size_t i = 0; i < segs.size(); ++i) {
            const auto& s = segs[i];
#ifdef HAS_LEFT
#ifdef HAS_PIECES
            auto c = cut ? eng.ConvertClause(s, s, ms, false, 9, true, false, true, true, ctx, full, fullR) : ConvertPart(eng, i, s, ms, 9, true, false, true, true, ctx);
#else
            auto c = cut ? eng.ConvertClause(s, s, ms, false, 9, true, false, true, true, ctx, plain) : ConvertPart(eng, i, s, ms, 9, true, false, true, true, ctx);
#endif
#else
            auto c = ConvertPart(eng, i, s, ms, 9, true, false, true, true, ctx);
#endif
            const std::wstring top = c.empty() ? s : c[0].text;
            if (!c.empty()) ctx = top;
            T += top;
            if (segs.size() == 1) for (const auto& x : c) L += (L.empty() ? L"" : L"|") + x.text;
        }
        total += std::chrono::duration<double, std::milli>(std::chrono::high_resolution_clock::now() - t0).count(); ++n;
        out << W2U(T) << "\t" << segs.size() << "\t" << W2U(L) << "\n";
    }
    printf("%zu clauses, %.3f ms each\n", n, n ? total / n : 0.0);
}

