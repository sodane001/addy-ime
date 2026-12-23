// keys.cpp <addy_stat.bin> <prefix file> <out> : every key of the statistical dictionary that starts with one of the prefixes: reading, spelling, lid, rid, cost
#include <windows.h>
#include <cstdio>
#include <fstream>
#include <functional>
#include <string>
#include <vector>
#include <algorithm>
#include "StatEngine.h"
static std::string U8(std::wstring_view w) { if (w.empty()) return ""; int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr); std::string s(n, 0); WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr); return s; }
static std::wstring W(const std::string& s) { int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0); std::wstring w(n, 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n); return w; }
int wmain(int argc, wchar_t** argv) {
    MappedStatDict d; if (argc < 4 || !d.Open(argv[1])) { fprintf(stderr, "no dictionary\n"); return 1; }
    std::ifstream f(argv[2]); std::ofstream o(argv[3], std::ios::binary); std::string l; size_t n = 0;
    while (std::getline(f, l)) {
        while (!l.empty() && (l.back() == '\r' || l.back() == '\n')) l.pop_back();
        bool exact = !l.empty() && l.back() == '='; if (exact) l.pop_back();
        std::wstring p = W(l); if (p.empty()) continue;
        MappedStatDict::Cursor c = d.Root(); bool ok = true; for (wchar_t ch : p) if (!d.Advance(c, ch)) { ok = false; break; }
        if (!ok) continue;
        std::function<void(MappedStatDict::Cursor, std::wstring&)> go = [&](MappedStatDict::Cursor c0, std::wstring& r) {
            uint32_t cnt = 0; const AddyStatToken* t = d.Exact(c0, cnt);
            for (uint32_t k = 0; k < cnt; ++k) { o << U8(r) << '\t' << U8(d.Surface(t[k])) << '\t' << t[k].lid << '\t' << t[k].rid << '\t' << t[k].cost << '\n'; ++n; }
            if (exact || r.size() > 14) return;
            for (wchar_t ch = 0x3041; ch <= 0x30FC; ++ch) { if (ch > 0x3096 && ch < 0x30FC) continue; MappedStatDict::Cursor x = c0; if (d.Advance(x, ch)) { r.push_back(ch); go(x, r); r.pop_back(); } }
        };
        go(c, p);
    }
    printf("%zu tokens\n", n);
}
