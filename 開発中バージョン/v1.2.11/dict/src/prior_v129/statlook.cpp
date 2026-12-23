// stdin lines (UTF-8): reading  -> prints reading \t surface:lid:cost ... (all tokens, sorted by cost)
#include "StatEngine.h"
#include <cstdio>
#include <iostream>
#include <string>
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
    MappedStatDict d;
    if (!d.Open(argv[1])) { fprintf(stderr, "open failed\n"); return 2; }
    std::string ln;
    while (std::getline(std::cin, ln)) {
        if (!ln.empty() && ln.back() == '\r') ln.pop_back();
        std::wstring r = U2W(ln);
        uint32_t cnt = 0;
        const AddyStatToken* t = d.Lookup(r, cnt);
        std::vector<std::pair<int, std::wstring>> v;
        for (uint32_t k = 0; t && k < cnt; ++k)
            v.push_back({t[k].cost, std::wstring(d.Surface(t[k])) + L":" + std::to_wstring(t[k].lid) + L":" + std::to_wstring(t[k].cost) + L":" + std::to_wstring(d.GroupOf(t[k].lid))});
        std::sort(v.begin(), v.end());
        std::wstring o = r;
        for (auto& x : v) o += L"\t" + x.second;
        std::cout << W2U(o) << "\n";
    }
    return 0;
}
