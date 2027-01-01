// Check native tree traversal against the training library's raw logits.
// rank.py --check writes one row of float features and an expected logit.
#define NOMINMAX
#include "Rank138.h"
#include <fstream>
#include <iostream>

int wmain(int argc,wchar_t** argv) {
    if (argc!=2) return 1;
    std::ifstream f(argv[1],std::ios::binary);
    if (!f) return 2;
    size_t n=0,left=0;
    AddyRank138::Features row;
    float maxdiff=0.f;
    while (f.read(reinterpret_cast<char*>(row.data()),sizeof(row))) {
        float expected=0.f;
        if (!f.read(reinterpret_cast<char*>(&expected),sizeof(float))) return 3;
        const auto score=AddyRank138::LogOdds(row);
        if (!std::isfinite(expected) || !std::isfinite(score)) return 4;
        maxdiff=std::max(maxdiff,std::abs(score-expected));
        ++n;
        if (row[AddyRank138::HasLeft]) ++left;
    }
    if (!f.eof() || f.gcount() || !left || left==n) return 5;
    std::cout << "observations=" << n << " continued=" << left << " maximum_logit_error=" << maxdiff << "\n";
    return maxdiff<.00005f?0:6;
}
