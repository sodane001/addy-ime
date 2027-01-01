#include "Dictionary.h"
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
// usage: probe <dictDir> <words.txt> <out.txt> ; each line "reading" or "ctx<TAB>reading"
int wmain(int argc, wchar_t** argv) {
    std::wstring dir = argv[1]; if (dir.back() != L'\\') dir += L'\\';
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    DictionaryEngine eng;
    eng.OpenMappedDictsFromPaths(dir + L"addy_dict.bin", dir + L"addy_en.bin", dir + L"addy_net.bin",
                                 dir + L"addy_extra.bin", dir + L"addy_lm.bin");
    std::ifstream in(argv[2], std::ios::binary);
    std::ofstream out(argv[3], std::ios::binary);
    std::string ln;
    while (std::getline(in, ln)) {
        if (!ln.empty() && ln.back() == '\r') ln.pop_back();
        if (ln.size() >= 3 && (unsigned char)ln[0] == 0xEF) ln = ln.substr(3);
        if (ln.empty()) continue;
        std::wstring w = U2W(ln), ctx;
        size_t t = w.find(L'\t');
        if (t != std::wstring::npos) { ctx = w.substr(0, t); w = w.substr(t + 1); }
        auto c = eng.Convert(w, w, false, false, 9, true, false, true, true, ctx);
        std::wstring line = ctx + L"|" + w + L" => ";
        for (size_t k = 0; k < c.size() && k < 8; ++k) { if (k) line += L" / "; line += c[k].text + L"{" + c[k].annotation + L"}"; }
        std::vector<DictionaryEngine::ViterbiNode> p;
        line += L"  ## VIT: ";
        if (eng.ViterbiDecode(w, p, false, false)) for (auto& nd : p) line += nd.surface + L"(" + std::to_wstring(nd.kind) + L") ";
        out << W2U(line) << "\n";
    }
    return 0;
}
