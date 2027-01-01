// Standalone verification for the shipped CPU implementation. Build with
// the same compiler settings as the engine (-DADDY_SCALAR to test fallback).
#include "ContextModel.h"
#include <fstream>
#include <chrono>
#include <cstdio>
#include <iomanip>

static std::wstring FromUtf8(const std::string& s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
    return w;
}

int wmain(int argc, wchar_t** argv) {
    if (argc != 4) return 1;
    AddyContextModel model;
    if (!model.Open(argv[1])) { std::puts("Invalid model"); return 2; }
    std::ifstream in(argv[2], std::ios::binary);
    std::ofstream out(argv[3], std::ios::binary);
    if (!in || !out) return 3;
    out << std::setprecision(8);
    std::string line;
    size_t count = 0, active = 0;
    double elapsed = 0;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const auto s = FromUtf8(line);
        std::vector<std::wstring_view> fields;
        for (size_t p = 0; p < s.size();) {
            size_t q = s.find(L'\t', p);
            fields.push_back(std::wstring_view(s).substr(p, q - p));
            if (q == std::wstring::npos) break;
            p = q + 1;
        }
        if (fields.size() < 3) return 4;
        const auto t0 = std::chrono::steady_clock::now();
        ++count;
        const auto text = fields.size() >= 4 ? fields[3] : std::wstring_view();
        AddyContextModel::Sentence state(model, text);
        float scores[15] = {};
        for (size_t i = 1; fields[2] != L"1" && i < 15 && 3 + 5*i < fields.size(); ++i) {
            scores[i] = state.Difference(fields[3 + 5*i]);
            if (!std::isfinite(scores[i])) return 5;
            if (scores[i] != 0.f) ++active;
        }
        elapsed += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        for (int i = 0; i < 15; ++i) out << scores[i] << (i == 14 ? '\n' : '\t');
    }
    std::printf("%zu sentences, %zu comparisons, %.3f ms per sentence\n", count, active, elapsed*1000/count);
    return count ? 0 : 6;
}
