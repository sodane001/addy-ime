// Standalone ADGL/ADSV checks. No IME service, user settings or OS dictionary.
// model138_unit <addy_glyph.bin> <addy_semantic.bin> [candidate contexts.tsv]
#define NOMINMAX
#include "Glyph138.h"
#include "Semantic138.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <utility>

namespace G = AddyGlyph138;
using S = AddySemantic138;

static std::wstring wide(const std::string& s) {
    const int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), (int)s.size(), nullptr, 0);
    std::wstring result(n, 0);
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), (int)s.size(), result.data(), n);
    return result;
}

template<typename T> static bool finite(const T& data) {
    return std::all_of(data.begin(), data.end(), [](float x){ return std::isfinite(x); });
}
static bool same(float a, float b) { return std::abs(a - b) < 0.0002f; }

int wmain(int argc, wchar_t** argv) {
    if (argc < 3 || argc > 4) return 1;
    AddyContextModel glyph;
    S vectors;
    if (glyph.OpenGlyph(argv[2]) || vectors.Open(argv[1]) || glyph.IsOpen() || vectors.IsOpen()) return 2;
    if (!glyph.OpenGlyph(argv[1]) || !vectors.Open(argv[2])) return 3;
    size_t seen = 0, scored = 0, known = 0, both = 0, compared = 0;
    AddyContextModel::Workspace reused;
    const auto compare = [&](const std::wstring& x, const std::wstring& y, size_t h, size_t t) {
        ++seen;
        for (bool extended : {false, true}) {
            const auto a = vectors.Compare(x, y, h, t, extended);
            const auto b = vectors.Compare(y, x, h, t, extended);
            if (!finite(a) || !finite(b) || !same(a[S::Pair], b[S::Pair]) || std::abs(a[S::Pair]) > 1.0001f ||
                !same(a[S::MaxA], b[S::MaxB]) || !same(a[S::RankA], b[S::RankB]) ||
                !same(a[S::MeanA], b[S::MeanB])) return 4;
            for (auto k : {S::RankDiff, S::MeanDiff, S::Balance, S::PeakDiff, S::NormalizedDiff,
                           S::Weighted, S::WeightedDiff, S::ClosestPeak, S::MaxWeighted})
                if (!same(a[k], -b[k])) return 5;
            known += a[S::Mode] != 0;
            both += a[S::Mode] == 2;
        }
        G::Sentence a(glyph,x,reused), b(glyph,y,reused), c(glyph,x), d(glyph,y);
        const auto u = G::Compare(a,b,h,t,true);
        const auto v = G::Compare(d,c,h,t,true);
        const auto w = G::Compare(a,b,h,t,false);
        if (!finite(u) || !finite(v) || !finite(w)) return 6;
        if (u[G::Valid] != v[G::Valid] || u[G::Valid] != w[G::Valid]) return 7;
        if (u[G::Valid]) {
            ++scored;
            for (auto k : {G::MeanDiff, G::LowDiff, G::TotalDiff, G::StartDiff, G::EndDiff,
                           G::FrequencyDiff, G::Adjusted, G::LowAdjusted, G::Before, G::After,
                           G::Boundary, G::Combined}) if (!same(u[k], -v[k])) return 8;
            if (!same(u[G::MeanA], v[G::MeanB]) || !same(u[G::MeanB], v[G::MeanA])) return 9;
            for (size_t k = G::MeanA; k < G::Before; ++k) if (!same(u[k], w[k])) return 10;
            ++compared;
        }
        return 0;
    };
    for (const auto& topic : {L"山道で", L"薬局で", L"学会の", L"駅の", L"銀行の", L"雨で"}) {
        for (const auto& ending : {L"を聞いた", L"を開く", L"が見えた", L"へ", L""}) {
            for (auto pair : {std::make_pair(L"講座",L"口座"),std::make_pair(L"川",L"皮"),
                              std::make_pair(L"橋",L"箸"),std::make_pair(L"会う",L"合う"),
                              std::make_pair(L"確認",L"かくにん")}) {
                const auto n = compare(std::wstring(topic) + pair.first + ending,
                                       std::wstring(topic) + pair.second + ending, wcslen(topic), wcslen(ending));
                if (n) return n;
            }
        }
    }
    if (argc == 4) {
        std::ifstream src(argv[3],std::ios::binary);
        if (!src) return 11;
        std::string line;
        for (size_t i=0; i<3000 && std::getline(src,line); ++i) {
            std::istringstream s(line);
            std::string x,y;
            size_t h,t;
            if (!(s >> h >> t) || s.get()!='\t' || !std::getline(s,x,'\t') || !std::getline(s,y)) return 12;
            const auto n = compare(wide(x),wide(y),h,t);
            if (n) {std::cerr << "line " << i+1 << " check " << n << "\n"; return n;}
        }
    }
    // Model calls reject empty edits, overlong contexts and bad offsets.
    for (auto n : {size_t(0),size_t(97),size_t(2000)}) {
        std::wstring x(n,L'か'),y(n,L'火');
        G::Sentence a(glyph,x),b(glyph,y);
        for (size_t h : {size_t(0),n,std::wstring_view::npos}) {
            if (G::Compare(a,b,h,0,true) != G::Features{} ||
                vectors.Compare(x,y,h,0) != S::Features{}) return 13;
        }
    }
    if (scored < 80 || both < 80 || compared != scored) return 14;
    glyph.Close(); vectors.Close();
    if (glyph.IsOpen() || vectors.IsOpen() || !vectors.Open(argv[2]) || !glyph.OpenGlyph(argv[1])) return 15;
    std::cout << "pairs=" << seen << " glyph=" << scored << " vector_queries=" << 2*seen
              << " known=" << known << " both=" << both << " cached_differences=0\n";
    return 0;
}
